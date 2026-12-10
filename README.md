# Campus Resource & Lab Operations Manager

A full-stack web application for managing college laboratories, equipment
bookings, faculty approvals and maintenance — with a **C++17** backend
(Crow + SQLite) and an HTML/CSS/JavaScript frontend.

> Current state: **Phase 7 complete: all features built and tested.** C++17 backend
> (46 REST endpoints, 515 passing tests, see [docs/testing.md](docs/testing.md)) and a full web app: role dashboards,
> equipment, labs with schedules, bookings with approvals, priority
> maintenance, notifications, users, analytics with charts, CSV/TXT report
> exports and the audit log. Phase 8 (deployment and final
> documentation) remains. See [docs/PROJECT_LOG.md](docs/PROJECT_LOG.md).

## Problem

Colleges track labs and equipment in paper registers and spreadsheets, which
leads to double bookings, unreported damage, slow repairs and no view of how
resources are used.

## Solution

One web platform with four roles — **Student, Faculty, Technician, Admin** —
where every rule (permissions, booking conflicts, equipment status changes)
is enforced by object-oriented C++ on the server.

## Documentation

| Document | Contents |
|---|---|
| [docs/architecture.md](docs/architecture.md) | layers, request flow, tech stack, design decisions |
| [docs/class-diagram.md](docs/class-diagram.md) | UML class diagrams and state machines |
| [docs/database-design.md](docs/database-design.md) | ER diagram, constraints, indexes, conflict query |
| [docs/oop-syllabus-mapping.md](docs/oop-syllabus-mapping.md) | IT23304 syllabus topic → code location |
| [docs/api.md](docs/api.md) | REST endpoints, request/response examples, error codes |
| [docs/PROJECT_LOG.md](docs/PROJECT_LOG.md) | phase status, roadmap, decisions |

## Requirements

| Tool | Tested version | Install (Windows) |
|---|---|---|
| GCC (MinGW-w64, UCRT) | 16.2 | `winget install BrechtSanders.WinLibs.POSIX.UCRT` (includes CMake + Ninja) |
| CMake | ≥ 3.20 (tested 4.4) | included above, or `winget install Kitware.CMake` |
| Ninja | 1.13 | included above |
| Git | 2.55 | `winget install Git.Git` |
| VS Code + extensions | — | *C/C++* and *CMake Tools* (Microsoft) |

C++ libraries (Crow, Asio, SQLite, GoogleTest) are **downloaded automatically**
by CMake on the first configure — nothing to install by hand.

On Linux/macOS any GCC ≥ 9 or Clang ≥ 10 with CMake and Ninja works the same way.

## Build, test and run

From the project folder:

```bash
cmake --preset dev
```

```bash
cmake --build --preset dev
```

```bash
ctest --preset dev
```

```bash
./build/dev/bin/crm_server
```

Then open <http://localhost:8080/> and sign in. The public status page is
at <http://localhost:8080/pages/status.html>.

### Configuration (environment variables)

| Variable | Default | Meaning |
|---|---|---|
| `CRM_PORT` | `8080` | HTTP port |
| `CRM_THREADS` | `4` | worker threads |
| `CRM_DB_PATH` | `<project>/data/campus.db` | SQLite database file |
| `CRM_FRONTEND_DIR` | `<project>/frontend` | folder served to the browser |
| `CRM_LOG_DIR` | `<project>/data/logs` | log and report output |
| `CRM_SCRIPTS_DIR` | `<project>/database` | folder containing `schema.sql` and `seed.sql` |
| `CRM_SEED_DEMO` | `0` | `1` = load `seed.sql` when the database is first created |
| `CRM_DEMO_PASSWORD` | – | gives every login-disabled seed account this password (hashed, never stored as text) |
| `CRM_ADMIN_EMAIL` / `CRM_ADMIN_PASSWORD` | – | create the first admin if the database has none |
| `CRM_SESSION_HOURS` | `8` | how long a login lasts (1–168) |
| `CRM_SECURE_COOKIES` | `0` | `1` adds the `Secure` cookie flag (use behind HTTPS) |

### Database

The first start creates `data/campus.db` from `database/schema.sql`. To get
the demo data (5 labs, 15 equipment items, 9 users, bookings and tickets),
start with `CRM_SEED_DEMO=1` on an empty database. To reset, stop the server
and delete the `data/` folder.

```bash
CRM_SEED_DEMO=1 ./build/dev/bin/crm_server
```

On Windows PowerShell (demo data + a password for all demo accounts):

```powershell
$env:CRM_SEED_DEMO = "1"; $env:CRM_DEMO_PASSWORD = "Campus2026"; .\build\dev\bin\crm_server.exe
```

Demo accounts (all with the password you chose): `admin@campus.edu`,
`meena.iyer@campus.edu` (faculty), `suresh.babu@campus.edu` (technician),
`asha.raman@campus.edu` (student). The full API is in [docs/api.md](docs/api.md).

## Project structure

```
backend/
  include/   headers (core, models, services, repositories, exceptions, database, util)
  src/       implementations + main.cpp + routes/ (HTTP handlers)
  tests/     GoogleTest unit tests
  demos/     small programs for syllabus topics that don't fit the app
frontend/    pages/, css/, js/, assets/
database/    schema.sql, seed.sql
docs/        architecture, diagrams, syllabus mapping, project log
```

## Tech stack

C++17 · Crow · SQLite · libsodium · GoogleTest · CMake · HTML5 ·
CSS3 · JavaScript · Chart.js (Phase 5)
