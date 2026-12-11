# LabOps: Campus Resource & Lab Operations Manager

A web application for booking college lab equipment and labs, approving
requests, and repairing broken equipment. The server is written in **C++17**
using object-oriented programming; the website is plain HTML, CSS and JavaScript.

IT23304 Object Oriented Programming - major project.

![Student dashboard](docs/screenshots/02-dashboard.png)

## The problem

In many colleges, lab equipment is booked in a paper register. Two groups turn
up for the same kit, broken equipment is handed out again because nobody wrote
the fault down, and repairs are done in random order. LabOps keeps all of this
in one place and makes the computer check the rules.

## Features

| Role | Can do |
|---|---|
| **Student** | Sign up, see equipment and labs, request equipment (a teacher approves it), cancel, report a problem |
| **Faculty** | Everything a student can, plus book whole labs (approved at once) and approve or reject students' requests |
| **Technician** | See the repair queue (most urgent first), take the next ticket, escalate, resolve |
| **Admin** | Everything, plus add equipment, labs and users, and download reports |

Rules the program checks:

- **No double booking.** If 20 multimeters exist and 18 are booked from 14:00 to 16:00, a request for 5 at 15:00 is refused with "Only 2 of 20 unit(s) are free".
- A student can have at most **3 active bookings**. Bookings that have ended don't count.
- Only staff can book a **whole lab**.
- A **High** or **Critical** problem report takes the item out of service until a technician repairs it. If it can't be repaired, it is retired.
- Every action checks the user's role on the **server**, not just in the browser.

## Screenshots

| | |
|---|---|
| ![Login](docs/screenshots/01-login.png) Login and sign-up | ![Equipment](docs/screenshots/03-equipment.png) Equipment & labs |
| ![Approvals](docs/screenshots/04-approvals.png) Faculty approvals | ![Repair queue](docs/screenshots/05-repair-queue.png) Technician repair queue |
| ![Admin](docs/screenshots/06-admin.png) Admin: users and reports | |

## How it is built

```
Browser (HTML + CSS + JavaScript)
      │  fetch("/api/...")  JSON
      ▼
Server.cpp        URLs → service functions (Crow web framework)
      ▼
Services          the rules: AuthService, BookingService, MaintenanceService, InventoryService, ReportService
      ▼
Repositories      Repository<T> template: load and save objects
      ▼
Database.cpp      SQLite file data/labops.db
```

### Main classes

```mermaid
classDiagram
    Person <|-- User
    User <|-- Student
    User <|-- Faculty
    User <|-- Technician
    User <|-- Admin
    Resource <|-- Equipment
    Resource <|-- Lab
    class User {
        <<abstract>>
        +title()* string
        +maxActiveBookings()* int
        +needsApproval() bool
        +canApprove() bool
        +canRepair() bool
        +canManage() bool
    }
    class Resource {
        <<abstract>>
        +kind()* string
        +describe() string
        +canBeBookedBy(User) bool
        +operator!() bool
    }
    class Repository~T~ {
        +findWhere() vector~T~
        +findById(id) T
        #fromRow(Row)* T
    }
    Repository <|-- UserRepository
    Repository <|-- ResourceRepository
    Repository <|-- BookingRepository
    Repository <|-- TicketRepository
    AppError <|-- ValidationError
    AppError <|-- PermissionError
    AppError <|-- ConflictError
```

### Database (4 tables)

`users` · `resources` (equipment and labs, told apart by `kind`) · `bookings` · `tickets`.
See [database/schema.sql](database/schema.sql).

## OOP syllabus coverage

| Unit | Topic | Where to find it |
|---|---|---|
| I | Classes, objects, constructors, destructors | every model class; `Database` opens the file in its constructor and closes it in its destructor (RAII) |
| I | Static members, `this`, `const`, `friend`, composition | `User::liveObjects()`; `Ticket::operator++` returns `*this`; `operator<<` is a friend of `DateTime`; `LabOps` holds all parts |
| II | Function overloading | `InventoryService::add(Equipment)` / `add(Lab)`; `toJson(...)` for every type in `Server.cpp` |
| II | Operator overloading | `DateTime` `<` `==` `<<`; `Resource::operator!`; `Ticket::operator++` (prefix and postfix) and `operator<` |
| II | Dynamic memory | `makeUser()` creates the right subclass with `std::make_shared` |
| III | Inheritance (multilevel, hierarchical) | `Person → User → Student/Faculty/Technician/Admin`; `Resource → Equipment/Lab` |
| III | Virtual functions, abstract classes | `User::title()` and `Resource::kind()` are pure virtual; `Lab::canBeBookedBy` overrides the base version |
| IV | Class template | `Repository<T>` |
| IV | Function templates | `csvLine<T>()`, `toJsonList<T>()`, `handle<Handler>()` |
| IV | STL | `vector`, `map`, `pair`, `priority_queue` (repair queue), `sort` and `max` (conflict check), `any_of` |
| IV | Namespaces, casts | everything is in `namespace labops`; `static_cast` (enums), `dynamic_cast` (repositories), `reinterpret_cast` (SQLite text) |
| V | Formatted I/O | `setw`, `setfill`, `left`/`right` in `DateTime` and the text report |
| V | File I/O | `importCsv()` reads `database/resources.csv` with `ifstream`; reports are saved with `ofstream` |
| V | Exceptions | `AppError` hierarchy with HTTP status codes; `importCsv()` catches, logs and rethrows with `throw;` |

The file-by-file explanation is in [docs/explanation.md](docs/explanation.md).

## Running it

You need a C++17 compiler (GCC/MinGW), CMake 3.20+ and Ninja. On Linux also
`sudo apt install libsodium-dev`. The other libraries (Crow, SQLite, GoogleTest,
and libsodium on Windows) are downloaded by CMake the first time.

```powershell
cmake --preset dev
cmake --build --preset dev
.\build\bin\labops.exe
```

Open **http://localhost:8080**. On the first run the program creates these demo
accounts (password `Campus2026`) and loads the equipment list from
[database/resources.csv](database/resources.csv):

| Email | Role |
|---|---|
| admin@campus.edu | Admin |
| meena@campus.edu | Faculty |
| suresh@campus.edu | Technician |
| asha@campus.edu, karthik@campus.edu | Student |

The data is kept in `data/labops.db`. Delete that file to start again.
Optional settings: `LABOPS_PORT` (default 8080) and `LABOPS_DATA` (folder for the database and reports).

## Tests

41 GoogleTest tests: models (dates, users, resources, tickets, CSV) and every
service rule (conflicts, limits, approvals, repairs, logins, permissions, reports).
Each service test uses a fresh in-memory database.

```powershell
ctest --preset dev
```

## API

| Method | URL | Who |
|---|---|---|
| POST | `/api/login`, `/api/logout`, `/api/register` | anyone |
| GET | `/api/me`, `/api/summary`, `/api/resources` | logged in |
| POST | `/api/resources` | admin |
| GET / POST | `/api/bookings` | logged in (own bookings) |
| GET | `/api/bookings/pending` | faculty, admin |
| POST | `/api/bookings/{id}/approve`, `/reject`, `/cancel` | approver / owner |
| POST | `/api/tickets` · GET `/api/tickets/mine` | logged in |
| GET | `/api/tickets/queue` · POST `/api/tickets/next`, `/api/tickets/{id}/accept`, `/escalate`, `/resolve` | technician, admin |
| GET / POST | `/api/users` | admin |
| GET | `/api/reports/resources.csv`, `bookings.csv`, `summary.txt` | admin |

Errors come back as `{"error": "message"}` with status 400, 401, 403, 404 or 409.

## Project structure

```
backend/include/   class declarations (.hpp)
backend/src/       class code (.cpp) and main.cpp
backend/tests/     unit tests
database/          schema.sql and resources.csv
frontend/          6 HTML pages, style.css, common.js
docs/              explanation, viva questions, report, demo guide, project log, screenshots
```

## Documents

| File | What it is |
|---|---|
| [docs/explanation.md](docs/explanation.md) | How the code works, file by file |
| [docs/viva-questions.md](docs/viva-questions.md) | 37 practice questions with answers |
| [docs/project-report.md](docs/project-report.md) | Final project report |
| [docs/demo-guide.md](docs/demo-guide.md) | Step-by-step script for the demo video |
| [docs/resume.md](docs/resume.md) | Résumé text and interview talking points |
| [docs/PROJECT_LOG.md](docs/PROJECT_LOG.md) | What was done and why |

## Ideas for later

Email notifications · recurring weekly bookings · a calendar view · QR codes on equipment · keeping logins after a server restart.
