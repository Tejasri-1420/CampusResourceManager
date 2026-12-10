# Software Architecture

## 1. What the system does

The Campus Resource & Lab Operations Manager replaces paper registers and
spreadsheets with one web application where:

- **Students** browse equipment and request bookings.
- **Faculty** reserve labs, book equipment and approve/reject student requests.
- **Technicians** work through a priority-ordered queue of maintenance tickets.
- **Administrators** manage users, labs and inventory, and see analytics,
  reports and the audit trail.

Every rule that matters (who may do what, whether a booking overlaps another,
whether a piece of equipment may change status) is enforced in **C++ on the
server**. The browser only displays data and sends requests.

## 2. Layered architecture

```mermaid
flowchart TB
    subgraph Browser["Presentation layer (browser)"]
        P["HTML pages + CSS"]
        JS["JavaScript modules<br/>(api.js fetch wrapper, page scripts, Chart.js)"]
    end

    subgraph Server["crm_server.exe (one C++17 process)"]
        subgraph API["API layer: Crow"]
            R["Route handlers<br/>backend/src/routes/*.cpp"]
            MW["currentUser() + SecurityHeaders middleware<br/>(session cookie -> current User; CSP and other headers)"]
        end
        subgraph BL["Business logic layer: crm_core"]
            S["Services<br/>Authentication, Booking, Inventory, Lab,<br/>Maintenance, Notification, Report"]
            M["Models<br/>User hierarchy, Equipment, Lab, Booking,<br/>MaintenanceRequest, Notification, AuditLog"]
        end
        subgraph DAL["Data access layer"]
            REPO["Repositories<br/>Repository&lt;T&gt; template + concrete repos"]
            DB["Database / Statement<br/>(RAII wrappers over sqlite3*)"]
        end
    end

    FILE[("campus.db<br/>SQLite file")]
    OUT[["CSV reports, logs<br/>(std::ofstream)"]]

    P --> JS
    JS -- "HTTP + JSON (REST)" --> R
    R --> MW
    R --> S
    S --> M
    S --> REPO
    REPO --> DB
    DB --> FILE
    S --> OUT
```

| Layer | Folder | Responsibility | Allowed to call |
|---|---|---|---|
| Presentation | `frontend/` | Pages, forms, tables, charts, calling the API | API only (HTTP) |
| API | `backend/src/routes/` | Parse request, authenticate, call a service, turn the result or exception into JSON + status code | Services |
| Business logic | `backend/src/services/`, `models/` | Validation, permissions, conflict detection, state transitions, reports | Repositories, models |
| Data access | `backend/src/repositories/`, `database/` | SQL (always parameterized), mapping rows to C++ objects | SQLite |
| Database | `database/schema.sql` | Tables, keys, constraints, indexes | — |

**Rule:** a layer only talks to the layer directly below it. Routes never
write SQL; repositories never check permissions; JavaScript never decides
whether a booking is allowed.

**Why `crm_core` is a separate library:** it contains every business rule and
does not include Crow. That means the unit tests link against exactly the
same code the server runs, without starting a web server.

## 3. Example request: a student books an oscilloscope

```mermaid
sequenceDiagram
    participant B as Browser (bookings.js)
    participant R as BookingRoutes (Crow)
    participant A as AuthenticationService
    participant S as BookingService
    participant Q as BookingRepository
    participant D as SQLite

    B->>R: POST /api/bookings {equipmentId, start, end, quantity}
    R->>A: userFromSession(cookie)
    A-->>R: unique_ptr<User> (actually a Student)
    R->>S: createBooking(user, request)
    S->>S: user.can(Permission::CreateBooking)?  else throw UnauthorizedAccessException
    S->>S: validate DateTime / TimeSlot  else throw ValidationException
    S->>D: BEGIN IMMEDIATE (transaction)
    S->>Q: findOverlapping(equipmentId, slot)
    Q->>D: SELECT ... WHERE start < ? AND end > ? (parameterized)
    S->>S: reserved + requested > total?  then throw BookingConflictException
    S->>Q: insert(booking)  (status = PENDING)
    S->>D: COMMIT
    S-->>R: Booking
    R-->>B: 201 Created {booking JSON}
    Note over R,B: Any AppException -> rollback, JSON error with its HTTP status (400/401/403/404/409)
```

## 4. Technology stack and why each piece was chosen

| Technology | Role | Why this one |
|---|---|---|
| **C++17** | All backend and business logic | Course requirement; gives us classes, templates, STL, exceptions, `std::optional`, `std::filesystem`. |
| **Crow** (v1.2.1) | HTTP server + routing + JSON | Required by the brief. Header-only, Flask-like routing (`CROW_ROUTE`), built-in JSON and middleware, so we need no separate JSON library. |
| **Asio** (standalone 1.30.2) | Networking engine used *inside* Crow | Crow cannot run without it. Header-only, no Boost needed. |
| **SQLite** (3.49.1 amalgamation) | Persistent relational database | Required. A single file, no server to install, full SQL with foreign keys, transactions and prepared statements. Compiled into our program from one `.c` file. |
| **libsodium** *(added in Phase 4)* | Password hashing (Argon2id) + secure random session tokens | The brief requires a reputable hashing library. libsodium is a widely audited crypto library; `crypto_pwhash_str` does salting and slow hashing correctly so we never invent our own crypto. |
| **GoogleTest** (1.15.2) | C++ unit tests | Most widely used C++ test framework; integrates with CMake/CTest and VS Code. |
| **HTML5 / CSS3 / JavaScript (ES modules)** | Frontend | Required. No framework: keeps the project explainable. |
| **Chart.js** *(added in Phase 5)* | Analytics charts | Allowed by the brief; loaded from a CDN, no build step. |
| **CMake + Ninja + GCC (MinGW-w64)** | Build system | CMake is required; `FetchContent` downloads all C++ dependencies automatically, so nothing has to be installed by hand. |
| **Git + GitHub, VS Code** | Version control, editor | Required. |

Dependencies are fetched by CMake on first configure — see `CMakeLists.txt`.

## 5. Key architectural decisions

| # | Decision | Reason |
|---|---|---|
| D1 | Business logic lives in `crm_core` (no Crow dependency) | Testable without HTTP; clear layer boundary. |
| D2 | Session token in an **HttpOnly, SameSite=Strict cookie**, server stores only a SHA-256 hash of it | JavaScript (and therefore an XSS bug) cannot read the token; a leaked database does not leak live sessions. |
| D3 | Frontend is served by the same Crow server | Same origin → cookies work, no CORS configuration, one process to deploy. |
| D4 | Times stored as `TEXT 'YYYY-MM-DD HH:MM'` (local campus time) | Human-readable in the DB, sorts correctly as text, easy overlap SQL. Parsed into a C++ `DateTime` value class. |
| D5 | Equipment "Booked" is **derived**, not stored | Equipment has a quantity and bookings are time-based; a stored "Booked" flag would go stale. `status` stores the physical state (Available / Under Maintenance / Damaged / Retired); "Booked" is reported when all units are reserved right now. |
| D6 | Pending bookings count towards conflicts | Prevents two pending requests for the last unit being approved together. Conflicts are re-checked at approval inside a transaction. |
| D7 | Every service method takes the acting `User&` and checks permissions itself | Authorization cannot be bypassed by calling the API directly. |
| D8 | Exceptions carry an HTTP status (`AppException::httpStatus()`) | One `try/catch` in the route layer converts any error into a consistent JSON response. |
| D9 | RAII for every resource (`Database`, `Statement`, `Transaction`, `std::unique_ptr<User>`) | No leaks or unfinalized statements even when an exception is thrown. |
| D10 | Audit logs are append-only (`AppendOnlyRepository` uses protected inheritance to hide update/delete) | Audit records must not be editable; the type system enforces it. |
