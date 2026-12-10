-- database/schema.sql
-- Campus Resource & Lab Operations Manager - schema version 1
--
-- Applied automatically by initializeDatabase() (backend/src/database/
-- DatabaseInitializer.cpp) the first time the server starts with an empty
-- database file. The whole script runs inside one transaction: either every
-- table is created or none is.
--
-- Conventions
--   * Every table has  id INTEGER PRIMARY KEY  (maps to PersistentEntity::id()).
--   * Enum columns are TEXT with a CHECK listing the allowed values; the
--     same names are produced by models::toString() in C++.
--   * Date-times are TEXT 'YYYY-MM-DD HH:MM' (campus local time). This
--     format sorts correctly as text, so  start_time < ?  works in SQL.
--   * Users are deactivated, never deleted, so their history stays intact
--     (hence ON DELETE RESTRICT on bookings, maintenance and audit logs).
--   * Foreign keys are switched on by the C++ code for every connection
--     (PRAGMA foreign_keys = ON).

-- ------------------------------------------------------------------ users
-- One table for all four roles ("single-table inheritance"). The role
-- column decides which C++ class (Student/Faculty/Technician/Admin) is built.
CREATE TABLE users (
    id              INTEGER PRIMARY KEY,
    full_name       TEXT    NOT NULL CHECK (length(full_name) BETWEEN 1 AND 100),
    email           TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    password_hash   TEXT    NOT NULL,          -- Argon2id string; '!' = login disabled
    role            TEXT    NOT NULL CHECK (role IN ('STUDENT', 'FACULTY', 'TECHNICIAN', 'ADMIN')),
    department      TEXT    NOT NULL DEFAULT '',
    roll_number     TEXT    UNIQUE,            -- students only
    year_of_study   INTEGER CHECK (year_of_study BETWEEN 1 AND 5),  -- students only
    designation     TEXT,                      -- faculty only
    specialization  TEXT,                      -- technicians only
    is_active       INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1)),
    created_at      TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime')),
    -- a student must have a roll number and year; nobody else may have them
    CHECK ((role = 'STUDENT') = (roll_number IS NOT NULL AND year_of_study IS NOT NULL))
);

-- --------------------------------------------------------------- sessions
-- Login sessions. Only a SHA-256 HASH of the token is stored, so a copy of
-- the database cannot be used to hijack sessions. (Used from Phase 4.)
CREATE TABLE sessions (
    id          INTEGER PRIMARY KEY,
    user_id     INTEGER NOT NULL REFERENCES users (id) ON DELETE CASCADE,
    token_hash  TEXT    NOT NULL UNIQUE,
    created_at  TEXT    NOT NULL,
    expires_at  TEXT    NOT NULL,
    CHECK (expires_at > created_at)
);

-- ------------------------------------------------------------------- labs
CREATE TABLE labs (
    id          INTEGER PRIMARY KEY,
    code        TEXT    NOT NULL UNIQUE,       -- e.g. 'CSL-101'
    name        TEXT    NOT NULL CHECK (length(name) BETWEEN 1 AND 100),
    building    TEXT    NOT NULL DEFAULT '',
    capacity    INTEGER NOT NULL CHECK (capacity BETWEEN 1 AND 500),
    open_time   TEXT    NOT NULL DEFAULT '08:00',
    close_time  TEXT    NOT NULL DEFAULT '18:00',
    is_active   INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1)),
    CHECK (open_time < close_time)
);

-- -------------------------------------------------------------- equipment
-- 'BOOKED' is deliberately NOT allowed: it is calculated from bookings.
CREATE TABLE equipment (
    id              INTEGER PRIMARY KEY,
    asset_tag       TEXT    NOT NULL UNIQUE,
    name            TEXT    NOT NULL CHECK (length(name) BETWEEN 1 AND 100),
    category        TEXT    NOT NULL CHECK (length(category) BETWEEN 1 AND 50),
    lab_id          INTEGER REFERENCES labs (id) ON DELETE RESTRICT,  -- NULL = in storage
    quantity_total  INTEGER NOT NULL CHECK (quantity_total BETWEEN 0 AND 10000),
    status          TEXT    NOT NULL DEFAULT 'AVAILABLE'
                    CHECK (status IN ('AVAILABLE', 'UNDER_MAINTENANCE', 'DAMAGED', 'RETIRED')),
    condition_note  TEXT    NOT NULL DEFAULT '',
    created_at      TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime')),
    updated_at      TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime'))
);

-- --------------------------------------------------------------- bookings
CREATE TABLE bookings (
    id             INTEGER PRIMARY KEY,
    user_id        INTEGER NOT NULL REFERENCES users (id) ON DELETE RESTRICT,
    resource_type  TEXT    NOT NULL CHECK (resource_type IN ('LAB', 'EQUIPMENT')),
    lab_id         INTEGER REFERENCES labs (id) ON DELETE RESTRICT,
    equipment_id   INTEGER REFERENCES equipment (id) ON DELETE RESTRICT,
    quantity       INTEGER NOT NULL DEFAULT 1 CHECK (quantity >= 1),
    start_time     TEXT    NOT NULL
                   CHECK (start_time GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9][0-9]:[0-9][0-9]'),
    end_time       TEXT    NOT NULL
                   CHECK (end_time GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9][0-9]:[0-9][0-9]'),
    purpose        TEXT    NOT NULL DEFAULT '' CHECK (length(purpose) <= 500),
    status         TEXT    NOT NULL DEFAULT 'PENDING'
                   CHECK (status IN ('PENDING', 'APPROVED', 'REJECTED', 'CANCELLED', 'COMPLETED')),
    decided_by     INTEGER REFERENCES users (id) ON DELETE RESTRICT,
    decision_note  TEXT    NOT NULL DEFAULT '',
    created_at     TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime')),
    updated_at     TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime')),
    CHECK (end_time > start_time),
    -- exactly one resource; a lab booking always reserves the whole lab
    CHECK ((resource_type = 'LAB' AND lab_id IS NOT NULL AND equipment_id IS NULL AND quantity = 1)
        OR (resource_type = 'EQUIPMENT' AND equipment_id IS NOT NULL AND lab_id IS NULL))
);

-- ------------------------------------------------------------ maintenance
CREATE TABLE maintenance (
    id               INTEGER PRIMARY KEY,
    equipment_id     INTEGER NOT NULL REFERENCES equipment (id) ON DELETE RESTRICT,
    reported_by      INTEGER NOT NULL REFERENCES users (id) ON DELETE RESTRICT,
    technician_id    INTEGER REFERENCES users (id) ON DELETE RESTRICT,
    priority         TEXT    NOT NULL CHECK (priority IN ('LOW', 'MEDIUM', 'HIGH', 'CRITICAL')),
    status           TEXT    NOT NULL DEFAULT 'OPEN'
                     CHECK (status IN ('OPEN', 'ASSIGNED', 'IN_PROGRESS', 'RESOLVED', 'UNREPAIRABLE')),
    description      TEXT    NOT NULL CHECK (length(description) BETWEEN 1 AND 1000),
    resolution_note  TEXT    NOT NULL DEFAULT '',
    reported_at      TEXT    NOT NULL,
    updated_at       TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M', 'now', 'localtime')),
    resolved_at      TEXT,
    -- anything past OPEN must have a technician
    CHECK (status = 'OPEN' OR technician_id IS NOT NULL),
    -- resolved_at is set exactly when the ticket is closed
    CHECK ((status IN ('RESOLVED', 'UNREPAIRABLE')) = (resolved_at IS NOT NULL))
);

-- ---------------------------------------------------------- notifications
CREATE TABLE notifications (
    id          INTEGER PRIMARY KEY,
    user_id     INTEGER NOT NULL REFERENCES users (id) ON DELETE CASCADE,
    type        TEXT    NOT NULL CHECK (type IN ('BOOKING_CREATED', 'BOOKING_APPROVED', 'BOOKING_REJECTED',
                                                 'BOOKING_CANCELLED', 'MAINTENANCE_UPDATE', 'SYSTEM')),
    message     TEXT    NOT NULL CHECK (length(message) BETWEEN 1 AND 500),
    is_read     INTEGER NOT NULL DEFAULT 0 CHECK (is_read IN (0, 1)),
    created_at  TEXT    NOT NULL
);

-- ------------------------------------------------------------- audit_logs
CREATE TABLE audit_logs (
    id           INTEGER PRIMARY KEY,
    user_id      INTEGER REFERENCES users (id) ON DELETE RESTRICT,  -- NULL = system
    action       TEXT    NOT NULL,
    entity_type  TEXT    NOT NULL DEFAULT '',
    entity_id    INTEGER,
    details      TEXT    NOT NULL DEFAULT '',
    created_at   TEXT    NOT NULL
);

-- The audit trail is append-only, enforced by the database itself (the C++
-- AuditLogRepository also offers no update/delete - defence in depth).
CREATE TRIGGER audit_logs_no_update BEFORE UPDATE ON audit_logs
BEGIN
    SELECT RAISE(ABORT, 'audit_logs is append-only');
END;

CREATE TRIGGER audit_logs_no_delete BEFORE DELETE ON audit_logs
BEGIN
    SELECT RAISE(ABORT, 'audit_logs is append-only');
END;

-- ---------------------------------------------------------------- indexes
-- The first two make booking conflict detection fast: it always filters by
-- one resource and a time range.
CREATE INDEX idx_bookings_equipment_time ON bookings (equipment_id, start_time, end_time);
CREATE INDEX idx_bookings_lab_time       ON bookings (lab_id, start_time, end_time);
CREATE INDEX idx_bookings_user           ON bookings (user_id, status);
CREATE INDEX idx_bookings_status         ON bookings (status);
CREATE INDEX idx_equipment_lab           ON equipment (lab_id);
CREATE INDEX idx_equipment_category      ON equipment (category);
CREATE INDEX idx_maintenance_status      ON maintenance (status, priority);
CREATE INDEX idx_maintenance_technician  ON maintenance (technician_id);
CREATE INDEX idx_notifications_user      ON notifications (user_id, is_read);
CREATE INDEX idx_sessions_user           ON sessions (user_id);
CREATE INDEX idx_audit_created           ON audit_logs (created_at);

-- Must match kCurrentSchemaVersion in DatabaseInitializer.hpp.
PRAGMA user_version = 1;
