# LabOps: Campus Resource & Lab Operations Manager

[![CI](https://github.com/Tejasri-1420/CampusResourceManager/actions/workflows/ci.yml/badge.svg)](https://github.com/Tejasri-1420/CampusResourceManager/actions/workflows/ci.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)
![SQLite](https://img.shields.io/badge/database-SQLite-informational)
![Tests](https://img.shields.io/badge/tests-516%20passing-brightgreen)

A full-stack web application that replaces paper registers and spreadsheets
for college laboratories. Students and faculty book labs and equipment without
double bookings, faculty approve requests, technicians work through a
priority-ordered repair queue, and administrators see utilization reports
and a tamper-proof audit trail.

The backend is **object-oriented C++17** (Crow web framework + SQLite); the
frontend is plain **HTML, CSS and JavaScript**. Built as the major project for
the IT23304 *Object Oriented Programming* course: every syllabus unit is used
in real application code ([mapping](docs/oop-syllabus-mapping.md)).

![Student dashboard](docs/screenshots/02-dashboard-student.png)

---

## Contents
[Problem](#problem-statement) · [Features](#features) · [Screenshots](#screenshots) ·
[Architecture](#architecture) · [Classes](#class-design) · [Database](#database) ·
[Tech stack](#technology-stack) · [Install & run](#installation) · [Tests](#testing) ·
[Deployment](#deployment) · [API](#api) · [OOP mapping](#oop-syllabus-mapping) ·
[Docs](#documentation) · [Future work](#future-improvements)

## Problem statement

Most colleges manage labs and equipment with paper registers, spreadsheets
and messages. This causes:

- **Double bookings**: two classes turn up for the same lab, or more kits are
  promised than exist.
- **Lost damage reports**: broken equipment keeps getting issued because
  nobody recorded the fault.
- **Slow, unordered repairs**: technicians can't tell what is urgent.
- **No accountability or data**: who approved what, and which labs are
  actually used, is unknown.

**LabOps** puts the whole workflow in one web app with four roles. Every
rule (who may do what, conflict detection, equipment status) is enforced by
the C++ server, never just by the browser.

## Features

| Role | Can do |
|---|---|
| **Student** | Browse and search equipment with live availability · request equipment for a time slot · cancel own requests · report damaged equipment · get notifications |
| **Faculty** | Everything a student can, plus reserve **labs** · approve or reject student requests (with a reason) · own bookings are approved instantly |
| **Technician** | Maintenance queue sorted by priority · accept the next ticket · start, resolve or mark unrepairable · escalate priority · personal worklist |
| **Admin** | Manage equipment, labs and user accounts · approve any booking · assign technicians · **analytics** with charts · **CSV/TXT report exports** · **audit log** |

**Highlights**

- **Booking conflict detection**: a sweep-line algorithm finds the *peak*
  number of units in use during a requested slot (not just the sum of
  overlaps), so 3 projectors can serve 3 overlapping bookings but never 4.
  The check and the insert run in one database transaction, and a test with
  10 threads racing for the last 3 units confirms nobody is overbooked.
- **Priority maintenance**: a `std::priority_queue`-based queue serves
  CRITICAL before LOW (oldest first within a level). Reporting serious damage
  takes the item out of service, and fixing it puts the item back.
- **Role-based authorization**: four `User` subclasses each override
  `permissions()`; every endpoint checks a permission on the server. 255
  automated tests call every endpoint as every role.
- **Security**: Argon2id password hashing (libsodium), HttpOnly SameSite
  session cookies (only a SHA-256 hash is stored), login throttling, strict
  Content-Security-Policy, no `innerHTML`, all SQL parameterised.
- **Reports**: usage, maintenance and inventory reports as CSV (Excel) or
  aligned text, produced by a polymorphic `ReportWriter` hierarchy.
- **Audit trail**: sensitive actions are logged; the repository has no
  update/delete (protected inheritance) and database triggers block changes.
- **Responsive UI**: dark theme, works on phones, no framework or build step.

## Screenshots

| | |
|---|---|
| ![Login](docs/screenshots/01-login.png) **Login** | ![Faculty dashboard](docs/screenshots/03-dashboard-faculty.png) **Faculty dashboard** |
| ![Admin dashboard](docs/screenshots/04-dashboard-admin.png) **Admin dashboard** | ![Equipment](docs/screenshots/05-equipment.png) **Equipment with live availability** |
| ![Approvals](docs/screenshots/06-bookings-approvals.png) **Booking approvals** | ![Lab schedule](docs/screenshots/07-lab-schedule.png) **Lab week schedule** |
| ![Maintenance](docs/screenshots/08-maintenance-queue.png) **Maintenance queue (most urgent first)** | ![Analytics](docs/screenshots/09-analytics.png) **Analytics & reports** |
| ![Audit log](docs/screenshots/10-audit-log.png) **Audit log** | ![Users](docs/screenshots/11-users.png) **User management** |

<img src="docs/screenshots/12-mobile-dashboard.png" alt="Mobile view" width="260"> **On a phone**

## Architecture

A layered design: each layer only talks to the one below it. Business rules
live in `crm_core`, which doesn't know about HTTP, so they are unit-tested
without a server.

```mermaid
flowchart TB
    subgraph Browser["Browser"]
        UI["HTML pages + CSS<br/>JavaScript modules, Chart.js"]
    end
    subgraph Server["crm_server: one C++17 process"]
        R["API layer (Crow)<br/>routes, JSON, session cookie, security headers"]
        S["Services<br/>Auth · Booking · Inventory · Lab · Maintenance · Notification · Report"]
        M["Models<br/>User hierarchy · Equipment · Lab · Booking · MaintenanceRequest · ..."]
        REPO["Repositories<br/>Repository&lt;T&gt; template"]
        DB["Database · Statement · Transaction<br/>(RAII over sqlite3)"]
    end
    FILE[("campus.db<br/>SQLite")]
    OUT[["Exported reports<br/>(std::ofstream)"]]
    UI -- "HTTP + JSON (REST)" --> R --> S
    S --> M
    S --> REPO --> DB --> FILE
    S --> OUT
```

Details: [docs/architecture.md](docs/architecture.md).

## Class design

```mermaid
classDiagram
    direction LR
    class PersistentEntity {
        <<abstract>>
        +id()
    }
    class User {
        <<abstract>>
        +permissions()*
        +dashboardWidgets()*
        +maxActiveBookings()
    }
    class Repository~Entity~ {
        <<template>>
        +insert()
        +update()
        +findById()
        +remove()
    }
    class ReportWriter {
        <<abstract>>
        +write()*
        +extension()*
    }
    class MaintenanceQueue {
        private priority_queue
        +push()
        +pop()
    }
    PersistentEntity <|-- User
    User <|-- Student
    User <|-- Faculty
    User <|-- Technician
    User <|-- Admin
    PersistentEntity <|-- Equipment
    PersistentEntity <|-- Lab
    PersistentEntity <|-- Booking
    PersistentEntity <|-- MaintenanceRequest
    Repository <|-- BookingRepository
    Repository <|-- EquipmentRepository
    Repository <|-- AppendOnlyRepository : protected
    AppendOnlyRepository <|-- AuditLogRepository
    ReportWriter <|-- CsvReportWriter
    ReportWriter <|-- TextReportWriter
```
The full UML (all members, services, exceptions, state machines) is in
[docs/class-diagram.md](docs/class-diagram.md).

## Database

8 tables with foreign keys, CHECK constraints, indexes and triggers that make
the audit log append-only.

```mermaid
erDiagram
    USERS ||--o{ SESSIONS : "logs in with"
    USERS ||--o{ BOOKINGS : "requests / approves"
    USERS ||--o{ MAINTENANCE : "reports / repairs"
    USERS ||--o{ NOTIFICATIONS : receives
    USERS ||--o{ AUDIT_LOGS : performs
    LABS ||--o{ EQUIPMENT : houses
    LABS ||--o{ BOOKINGS : "is reserved by"
    EQUIPMENT ||--o{ BOOKINGS : "is reserved by"
    EQUIPMENT ||--o{ MAINTENANCE : needs
```

All columns and constraints, plus the conflict query, are in
[docs/database-design.md](docs/database-design.md).

## Technology stack

| Layer | Technology | Why |
|---|---|---|
| Language | **C++17** (GCC 16 / GCC 13) | The course language; RAII, templates, STL |
| Web framework | **Crow 1.2** + standalone Asio | Small, header-only HTTP/REST framework for C++ |
| Database | **SQLite 3.49** | A real SQL database in one file, no server to install |
| Passwords | **libsodium** (Argon2id) | Industry-standard memory-hard password hashing |
| Tests | **GoogleTest 1.15** | Standard C++ test framework |
| Build | **CMake + Ninja** | Downloads all C++ libraries automatically |
| Frontend | **HTML5, CSS3, JavaScript (ES modules)** | No framework, no build step |
| Charts | **Chart.js 4.4** | Loaded with Subresource Integrity |
| Deployment | Windows release bundle · **Docker** · GitHub Actions CI | |

## Installation

### Requirements (Windows)

| Tool | Tested version | Install |
|---|---|---|
| GCC (MinGW-w64, UCRT) + CMake + Ninja | GCC 16.2, CMake 4.4 | `winget install BrechtSanders.WinLibs.POSIX.UCRT` |
| Git | 2.55 | `winget install Git.Git` |
| VS Code (optional) | | extensions *C/C++* and *CMake Tools* |

On **Linux**: `sudo apt install g++ cmake ninja-build pkg-config libsodium-dev`
(this is what CI uses on Ubuntu 24.04).

Crow, Asio, SQLite, libsodium (Windows) and GoogleTest are **downloaded
automatically** by CMake on the first configure.

### Build and run (development)

```powershell
git clone https://github.com/Tejasri-1420/CampusResourceManager.git
```

```powershell
cd CampusResourceManager
```

```powershell
cmake --preset dev
```

```powershell
cmake --build --preset dev
```

Start the server **with demo data** (9 users, 5 labs, 15 equipment items,
bookings and tickets) and a password for all demo accounts:

```powershell
$env:CRM_SEED_DEMO = "1"; $env:CRM_DEMO_PASSWORD = "Campus2026"; .\build\dev\bin\crm_server.exe
```

Open **http://localhost:8080** and sign in with any demo account and the
password you chose:

| Role | Email |
|---|---|
| Admin | `admin@campus.edu` |
| Faculty | `meena.iyer@campus.edu` |
| Technician | `suresh.babu@campus.edu` |
| Student | `asha.raman@campus.edu` |

Demo data is loaded only when the database is first created. To start over,
stop the server and delete the `data` folder. All settings are listed in
[docs/deployment.md](docs/deployment.md).

## Testing

**516 automated tests** (GoogleTest) cover the models, algorithms, database,
services and HTTP API. They include a 255-case role × endpoint authorization
matrix, 156 malformed or hostile requests, and a multi-threaded booking race.
They pass on Windows (Debug and optimised Release builds) and on Linux in CI.

```powershell
ctest --preset dev -j 8
```

[docs/testing.md](docs/testing.md) explains how to run individual tests and
maps every test case required by the project brief (authentication,
equipment, booking, maintenance, database) to the test that proves it.

## Deployment

| Option | Command | Verified |
|---|---|---|
| **Windows bundle** (no compiler needed on the target PC) | `.\scripts\package-windows.ps1` → unzip → `start-server.ps1` | by hand: clean folder, restart keeps data |
| **Docker** (Linux server / cloud) | `copy .env.example .env` → `docker compose up -d --build` | by CI on every push: build, run, restart, data persists |

Secrets (the first admin's password) come from a `server.env` / `.env` file
that git ignores; the database lives in a folder or Docker volume that
survives upgrades. Full guide, HTTPS and backups:
[docs/deployment.md](docs/deployment.md).

## API

46 REST endpoints under `/api` (JSON in, JSON out, errors as
`{"error":{"code","message"}}`). For example:

| Method | Path | Who |
|---|---|---|
| `POST` | `/api/auth/login` | anyone |
| `GET` | `/api/equipment?q=&category=&labId=` | logged in |
| `POST` | `/api/bookings` | student, faculty, admin |
| `PUT` | `/api/bookings/{id}/approve` | faculty, admin |
| `GET` | `/api/maintenance/next` | technician, admin |
| `GET` | `/api/reports/usage?from=&to=` | admin |
| `GET` | `/api/reports/{kind}/export?format=csv` | admin |

Every endpoint with examples: [docs/api.md](docs/api.md).

## OOP syllabus mapping

| IT23304 unit | Where it is used (examples) |
|---|---|
| **I** Overview of OOP, classes and objects | `User`, `Equipment`, `Booking` classes; constructors/destructors and RAII (`Database`, `Statement`, `Transaction`); static members (live-object counters, `DateTime::parse`); `const` and inline members; friend `operator<<`; a procedural-vs-OOP demo program |
| **II** Overloading | `DateTime` comparison and arithmetic operators; `Equipment::operator!`, `+=`/`-=`; `MaintenanceRequest::operator++` (escalate priority); `<<` / `>>` stream operators (CSV rows); dynamic memory with `unique_ptr` |
| **III** Inheritance and polymorphism | `PersistentEntity` → `User` → `Student`/`Faculty`/`Technician`/`Admin` (multilevel); virtual `permissions()`; abstract `ReportWriter` → CSV/Text; public, protected (`AppendOnlyRepository`) and private (`MaintenanceQueue`) inheritance |
| **IV** Templates and STL | `Repository<Entity, Key>` class template; `countBy<>` function template; namespaces; casts; `std::map`, `set`, `list`, `vector`, `priority_queue`; sweep-line algorithm with `std::sort` |
| **V** I/O, file I/O and exceptions | `iomanip` formatted reports (`setw`, `setprecision`); CSV import/export with `fstream`; report archive with `ofstream`; `AppException` hierarchy mapped to HTTP status codes; rethrowing; `noexcept` destructors |
Every topic with file, line and the test that proves it:
[docs/oop-syllabus-mapping.md](docs/oop-syllabus-mapping.md).

## Project structure

```
backend/
  include/      headers: core, models, services, repositories, database, security, routes, util
  src/          implementations, main.cpp, routes/ (HTTP handlers)
  tests/        516 GoogleTest tests
  demos/        3 small programs for syllabus topics outside the web app
frontend/       pages/ (HTML), css/, js/ (ES modules), assets/
database/       schema.sql, seed.sql (demo data)
docs/           architecture, diagrams, API, testing, deployment, report, screenshots
deploy/         Windows start scripts
scripts/        package-windows.ps1 (release bundle)
.github/        CI workflow (Linux build + tests, Docker smoke test)
Dockerfile, docker-compose.yml, .env.example
```

## Documentation

| Document | Contents |
|---|---|
| [architecture.md](docs/architecture.md) | layers, request flow, design decisions |
| [class-diagram.md](docs/class-diagram.md) | UML class diagrams and state machines |
| [database-design.md](docs/database-design.md) | ER diagram, constraints, indexes |
| [api.md](docs/api.md) | all REST endpoints |
| [oop-syllabus-mapping.md](docs/oop-syllabus-mapping.md) | syllabus topic → code → test |
| [testing.md](docs/testing.md) | how to test, required cases → tests |
| [deployment.md](docs/deployment.md) | Windows bundle, Docker, HTTPS, backups |
| [demo-guide.md](docs/demo-guide.md) | script for the demonstration video |
| [project-report.md](docs/project-report.md) | final project report |
| [resume.md](docs/resume.md) | résumé bullets and interview talking points |
| [PROJECT_LOG.md](docs/PROJECT_LOG.md) | phases, decisions, bugs found |

## Future improvements

- **Email notifications** for approvals and repairs (SMTP), in addition to in-app ones
- **PDF reports**: one more `ReportWriter` subclass
- **QR codes** on equipment: scan to see an item's status or report a fault
- **Recurring bookings** (e.g. "every Monday 9-11 this semester")
- **Single sign-on** with the college's existing accounts
- **PostgreSQL** option for many simultaneous users (only the `Database` layer changes)

## Author

Built by Tejasri as the IT23304 Object Oriented Programming major project.
