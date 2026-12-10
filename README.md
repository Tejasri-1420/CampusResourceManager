# Campus Resource & Lab Operations Manager

A full-stack web application for managing college laboratories, equipment
bookings, faculty approvals and maintenance — with a **C++17** backend
(Crow + SQLite) and an HTML/CSS/JavaScript frontend.

> 🚧 Under active development. Current state: **Phase 3 complete**: C++ OOP
> core, SQLite schema, repositories and 141 passing tests. The REST API and
> login are next. See [docs/PROJECT_LOG.md](docs/PROJECT_LOG.md).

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

Then open <http://localhost:8080/>. You should see **Backend online** with
the SQLite version and `C++17 (201703)`.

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

### Database

The first start creates `data/campus.db` from `database/schema.sql`. To get
the demo data (5 labs, 15 equipment items, 9 users, bookings and tickets),
start with `CRM_SEED_DEMO=1` on an empty database. To reset, stop the server
and delete the `data/` folder.

```bash
CRM_SEED_DEMO=1 ./build/dev/bin/crm_server
```

On Windows PowerShell:

```powershell
$env:CRM_SEED_DEMO = "1"; .\build\dev\bin\crm_server.exe
```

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

C++17 · Crow · SQLite · libsodium (Phase 4) · GoogleTest · CMake · HTML5 ·
CSS3 · JavaScript · Chart.js (Phase 5)
