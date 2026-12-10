# Database Design

Status: **implemented** (Phase 3). The source of truth is
[`database/schema.sql`](../database/schema.sql). Sample data is in
[`database/seed.sql`](../database/seed.sql). Both are tested in
`backend/tests/test_database.cpp`.

## 0. How the database is created and used

| Step | Code | What happens |
|---|---|---|
| Open | `database::Database` (`backend/src/database/Database.cpp`) | opens `data/campus.db` (or `CRM_DB_PATH`), creates the folder, turns on `foreign_keys`, `WAL` journal mode and `busy_timeout` |
| Create | `initializeDatabase()` (`DatabaseInitializer.cpp`) | if `PRAGMA user_version` is 0, runs `schema.sql` (and `seed.sql` when `CRM_SEED_DEMO=1`) inside one transaction |
| Query | `Statement` (`Statement.cpp`) | prepared statements with `?` placeholders and `bind()`, so user input is never pasted into SQL |
| Group changes | `Transaction` (`Transaction.cpp`) | RAII SAVEPOINT: commit, or roll back automatically on an exception |
| Map | `repositories/*Repository.cpp` | turn rows into C++ objects (`mapRow`) and objects into `?` values |

To start again with fresh demo data, stop the server, delete the `data/` folder and start it with `CRM_SEED_DEMO=1`.

**Changes from the first plan.** The `maintenance` table gained two CHECKs:
anything past OPEN needs a technician, and `resolved_at` is set exactly when a
ticket is closed. Triggers make `audit_logs` append-only. Foreign keys that
point to `users` use `ON DELETE RESTRICT`, because users are deactivated
rather than deleted, so their history stays.

## 1. ER diagram

```mermaid
erDiagram
    USERS ||--o{ SESSIONS : "logs in with"
    USERS ||--o{ BOOKINGS : "requests"
    USERS ||--o{ BOOKINGS : "approves (approved_by)"
    USERS ||--o{ MAINTENANCE : "reports"
    USERS ||--o{ MAINTENANCE : "is assigned (technician)"
    USERS ||--o{ NOTIFICATIONS : "receives"
    USERS ||--o{ AUDIT_LOGS : "performs"
    LABS ||--o{ EQUIPMENT : "houses"
    LABS ||--o{ BOOKINGS : "is reserved by"
    EQUIPMENT ||--o{ BOOKINGS : "is reserved by"
    EQUIPMENT ||--o{ MAINTENANCE : "needs"

    USERS {
        INTEGER id PK
        TEXT full_name "NOT NULL"
        TEXT email UK "NOT NULL, lower-case"
        TEXT password_hash "NOT NULL, Argon2id"
        TEXT role "CHECK STUDENT|FACULTY|TECHNICIAN|ADMIN"
        TEXT department
        TEXT roll_number UK "students only"
        INTEGER year_of_study
        TEXT designation "faculty only"
        TEXT specialization "technicians only"
        INTEGER is_active "0/1"
        TEXT created_at
    }
    SESSIONS {
        INTEGER id PK
        INTEGER user_id FK
        TEXT token_hash UK "SHA-256 of token"
        TEXT expires_at
        TEXT created_at
    }
    LABS {
        INTEGER id PK
        TEXT code UK "e.g. CSL-101"
        TEXT name "NOT NULL"
        TEXT building
        INTEGER capacity "CHECK > 0"
        TEXT open_time "HH:MM"
        TEXT close_time "HH:MM"
        INTEGER is_active
    }
    EQUIPMENT {
        INTEGER id PK
        TEXT asset_tag UK
        TEXT name "NOT NULL"
        TEXT category "NOT NULL"
        INTEGER lab_id FK
        INTEGER quantity_total "CHECK >= 0"
        TEXT status "CHECK AVAILABLE|UNDER_MAINTENANCE|DAMAGED|RETIRED"
        TEXT condition_note
        TEXT created_at
        TEXT updated_at
    }
    BOOKINGS {
        INTEGER id PK
        INTEGER user_id FK
        TEXT resource_type "CHECK LAB|EQUIPMENT"
        INTEGER lab_id FK "NULL for equipment"
        INTEGER equipment_id FK "NULL for lab"
        INTEGER quantity "CHECK > 0"
        TEXT start_time "YYYY-MM-DD HH:MM"
        TEXT end_time "CHECK end > start"
        TEXT purpose
        TEXT status "CHECK PENDING|APPROVED|REJECTED|CANCELLED|COMPLETED"
        INTEGER approved_by FK
        TEXT decision_note
        TEXT created_at
        TEXT updated_at
    }
    MAINTENANCE {
        INTEGER id PK
        INTEGER equipment_id FK
        INTEGER reported_by FK
        INTEGER technician_id FK "NULL until assigned"
        TEXT priority "CHECK CRITICAL|HIGH|MEDIUM|LOW"
        TEXT status "CHECK OPEN|ASSIGNED|IN_PROGRESS|RESOLVED|UNREPAIRABLE"
        TEXT description "NOT NULL"
        TEXT resolution_note
        TEXT reported_at
        TEXT updated_at
        TEXT resolved_at
    }
    NOTIFICATIONS {
        INTEGER id PK
        INTEGER user_id FK
        TEXT type
        TEXT message "NOT NULL"
        INTEGER is_read
        TEXT created_at
    }
    AUDIT_LOGS {
        INTEGER id PK
        INTEGER user_id FK "NULL for system"
        TEXT action "NOT NULL e.g. BOOKING_APPROVED"
        TEXT entity_type
        INTEGER entity_id
        TEXT details
        TEXT created_at
    }
```

**One extra table vs. the brief:** `SESSIONS`. Token-based login needs
somewhere to remember which token belongs to which user and when it expires.

## 2. Important constraints

| Table | Constraint | Purpose |
|---|---|---|
| all | `INTEGER PRIMARY KEY` | unique row id (maps to `long long id_` in C++) |
| users | `UNIQUE(email)`, `UNIQUE(roll_number)` | no duplicate accounts |
| users | `CHECK(role IN (...))` | only four roles exist |
| equipment | `FOREIGN KEY(lab_id) REFERENCES labs(id) ON DELETE RESTRICT` | cannot delete a lab that still holds equipment |
| bookings | `CHECK((lab_id IS NULL) <> (equipment_id IS NULL))` | a booking is for exactly one resource |
| bookings | `CHECK(end_time > start_time)` | no zero/negative length bookings |
| bookings | `CHECK(status IN (...))` | only valid states |
| maintenance | `FOREIGN KEY(technician_id) REFERENCES users(id)` | assigned technician must exist |
| sessions | `ON DELETE CASCADE` | deleting a user logs them out |

Constraints are a **second line of defence**: the C++ services validate first
and throw clear exceptions; the database guarantees integrity even if a bug
slips through.

## 3. Indexes

```sql
CREATE INDEX idx_bookings_equipment_time ON bookings(equipment_id, start_time, end_time);
CREATE INDEX idx_bookings_lab_time       ON bookings(lab_id, start_time, end_time);
CREATE INDEX idx_bookings_user           ON bookings(user_id);
CREATE INDEX idx_equipment_lab           ON equipment(lab_id);
CREATE INDEX idx_equipment_category      ON equipment(category);
CREATE INDEX idx_maintenance_status      ON maintenance(status, priority);
CREATE INDEX idx_notifications_user      ON notifications(user_id, is_read);
CREATE INDEX idx_audit_created           ON audit_logs(created_at);
```

The first two make conflict detection fast: overlap queries filter by resource
and time range.

## 4. Conflict detection query

Two time ranges `[s1, e1)` and `[s2, e2)` overlap exactly when
`s1 < e2 AND s2 < e1`. For equipment we also add up quantities:

```sql
SELECT COALESCE(SUM(quantity), 0)
FROM bookings
WHERE equipment_id = ?1
  AND status IN ('PENDING', 'APPROVED')
  AND start_time < ?3      -- existing starts before new ends
  AND end_time   > ?2;     -- existing ends after new starts
```

If `reserved + requested > quantity_total` → `BookingConflictException`.
For labs, any overlapping row is a conflict. The check and the insert run in
one `BEGIN IMMEDIATE` transaction so two simultaneous requests cannot both pass.

## 5. C++ objects ↔ database rows

| C++ | SQLite |
|---|---|
| one object (`Equipment`) | one row in `equipment` |
| `long long id_` | `id INTEGER PRIMARY KEY` |
| `enum class EquipmentStatus` | `TEXT` column, converted with `toString()` / `parseEquipmentStatus()` |
| `DateTime` | `TEXT 'YYYY-MM-DD HH:MM'` |
| `std::optional<long long>` | nullable `INTEGER` |
| `Student`/`Faculty`/... | one `users` table with a `role` column (single-table inheritance); `UserFactory` builds the right derived class from `role` |

A repository is the only place where this translation happens: it binds C++
values into `?` parameters and turns result rows back into objects.

**SQL injection:** every query uses `sqlite3_prepare_v2` + `sqlite3_bind_*`.
User input is never concatenated into SQL text.
