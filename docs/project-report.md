# Project Report
## LabOps: Campus Resource & Lab Operations Manager

**Course:** IT23304 Object Oriented Programming (major project)
**Repository:** https://github.com/Tejasri-1420/CampusResourceManager
**Version:** 1.0.0 (December 2026)

---

## Abstract

LabOps is a web application that manages a college's laboratories and
equipment: booking with automatic conflict detection, faculty approval,
damage reporting, priority-based repair, analytics and an audit trail. It
serves four roles (Student, Faculty, Technician, Administrator). The
server is written in object-oriented C++17 with the Crow web framework and
an SQLite database; the user interface is plain HTML, CSS and JavaScript.
All five units of the IT23304 syllabus are applied in the working code.
The project has 46 REST endpoints, 516 automated tests that pass on Windows
and Linux, and two deployment methods (a Windows release bundle and a Docker
image), both verified.

## 1. Introduction

Laboratories are shared, expensive and in constant demand. In most colleges
their use is coordinated with paper registers, spreadsheets and messages.
This project builds a single system in which the rules of lab use are
written once, in C++, and enforced for every user.

## 2. Problem statement

| Problem today | Consequence |
|---|---|
| Bookings in registers and chats | Two groups arrive for the same lab; more kits are promised than exist |
| Damage reported verbally | Broken equipment is issued again |
| Repairs handled first-come | Urgent faults wait behind cosmetic ones |
| No records | No accountability for approvals; no data for planning purchases |

## 3. Objectives

1. Let students and faculty book equipment and labs **without double
   bookings**, including partial quantities (e.g. 3 of 20 multimeters).
2. Give faculty an **approval workflow** for student requests.
3. Make damage reports automatically **block** broken equipment and feed a
   **priority repair queue** for technicians.
4. Give administrators **inventory, user management, analytics, exports and
   an audit log**.
5. Enforce **all permissions on the server**.
6. Apply every IT23304 syllabus unit **meaningfully**, not as isolated examples.

## 4. Requirements

**Functional (by role)**

| Role | Requirements |
|---|---|
| Student | register/login; search equipment with live availability; request equipment; cancel; report damage; notifications |
| Faculty | student features + reserve labs (approved immediately) + approve/reject student requests with a reason |
| Technician | priority queue; accept/assign; start; close as repaired or unrepairable; escalate; personal worklist |
| Admin | manage equipment, labs, users; approve any booking; assign technicians; analytics; CSV/TXT exports; audit log |

**Non-functional:** security (hashed passwords, session protection, CSRF and
XSS defences), correctness under concurrent requests, a responsive UI,
automated tests, one-command build, and documented deployment.

## 5. System design

### 5.1 Architecture
A layered architecture inside one C++ process:

| Layer | Responsibility | Code |
|---|---|---|
| Presentation | HTML pages, CSS design system, JavaScript ES modules | `frontend/` |
| API | HTTP routes, JSON, sessions, security headers | `backend/src/routes/` (`crm_api`) |
| Business logic | services and domain models | `backend/src/services`, `models` (`crm_core`) |
| Data access | `Repository<T>` template, RAII database wrappers | `backend/src/repositories`, `database` |
| Storage | SQLite file | `data/campus.db` |

The business-logic library does not depend on the web framework, so it is
tested without starting a server. Diagram: [architecture.md](architecture.md).

### 5.2 Class design
- `PersistentEntity` is the base of all stored objects.
- `User` is abstract, with `Student`, `Faculty`, `Technician` and `Admin`
  overriding `permissions()`, `dashboardWidgets()` and `maxActiveBookings()`.
- `Repository<Entity, Key>` is a class template reused by eight repositories.
  `AppendOnlyRepository` inherits it *protected*ly to hide update/delete.
- `MaintenanceQueue` inherits `std::priority_queue` *private*ly.
- `ReportWriter` is abstract, with `CsvReportWriter` and `TextReportWriter`.
- An `AppException` hierarchy covers validation, authorization, conflicts,
  not-found and database errors.

Full UML and state machines: [class-diagram.md](class-diagram.md).

### 5.3 Database design
8 tables: users, sessions, labs, equipment, bookings, maintenance_requests,
notifications and audit_logs. The design uses:
- foreign keys;
- CHECK constraints on every status, quantity and time range;
- indexes for the conflict query;
- triggers that make `audit_logs` append-only.

ER diagram: [database-design.md](database-design.md).

## 6. Implementation highlights

**Booking conflict detection.** Overlapping bookings of the same resource
are loaded and turned into +quantity/−quantity events. These are sorted
(end before start at the same minute) and swept, and the running maximum is
the **peak** number of units in use. A request is accepted only if
`peak + requested ≤ total units`. The check and the insert run in one
transaction, guarded by a mutex. Approval repeats the check, because things
may have changed (e.g. the item was reported broken).

**Priority maintenance.** A comparator orders tickets CRITICAL > HIGH >
MEDIUM > LOW, then oldest first. Reporting a HIGH/CRITICAL fault marks the
equipment DAMAGED. Closing the last open ticket as *repaired* returns it to
service; *unrepairable* retires it. `operator++` escalates priority.

**Security.**
- Passwords are hashed with Argon2id (libsodium) and a random salt.
- Sessions use a random token in an HttpOnly, SameSite=Strict cookie, and
  only its SHA-256 is stored.
- Failed logins are throttled.
- Every request checks a permission of the current user.
- All SQL is parameterised.
- Write requests must be JSON, which defends against CSRF.
- A strict Content-Security-Policy is set, and the UI never uses `innerHTML`.

**Reports.** Each report is built once as a `ReportTable`. A
`ReportWriter` chosen at run time writes it as RFC 4180 CSV or as an
aligned text report (`setw`, `setprecision`). Every export is archived with
`std::ofstream` and recorded in the audit log.

## 7. Application of the IT23304 syllabus

| Unit | Applied in |
|---|---|
| I: OOP overview, classes and objects | domain classes; constructors/destructors; RAII; static members; `const`; `friend`; `this`; procedural vs OOP demo |
| II: Overloading | `DateTime` operators; `Equipment::operator!`, `+=`/`-=`; `MaintenanceRequest::operator++`; `<<`/`>>` stream operators; dynamic memory with smart pointers |
| III: Inheritance and polymorphism | multilevel `PersistentEntity → User → Student`; public, protected and private inheritance; virtual functions; abstract classes |
| IV: Templates and STL | `Repository<Entity, Key>`; function templates; namespaces; casts; `map`, `set`, `list`, `vector`, `priority_queue`; algorithms |
| V: I/O, files and exceptions | formatted I/O; CSV file import/export; report archive; user-defined exception hierarchy; rethrowing |

Every topic, with file locations and the proving test:
[oop-syllabus-mapping.md](oop-syllabus-mapping.md).

## 8. Testing and results

| Measure | Result |
|---|---|
| Automated tests (GoogleTest) | **516**, all passing |
| Builds tested | Windows GCC 16 Debug and Release (`-O3`); Linux GCC (GitHub Actions) |
| Authorization matrix | 255 cases: every endpoint × every role and a visitor who isn't logged in |
| Hostile input | 156 malformed bodies plus bad URLs, SQL/script injection, forged cookies: always a clean 4xx error |
| Concurrency | 10 threads for the last 3 units: exactly 3 succeed |
| Manual checks | every page as every role (33 visits, no console errors); a full demo rehearsal |
| Compiler warnings in project code | 0 (`-Wall -Wextra -Wpedantic`) |

**Bugs found by testing, all fixed with regression tests:**
1. An unknown lab filter returned an empty list instead of 404 (robustness tests).
2. Finished bookings still counted towards a student's 3-booking limit
   until a list page tidied them (found while rehearsing the demo).
3. Report text lines were 2 characters wider than the table (writer tests).

Details: [testing.md](testing.md).

## 9. Deployment

- **Windows bundle:** `scripts/package-windows.ps1` produces a 2.3 MB zip
  (static `.exe`, website, SQL scripts, start script). It was tested in a
  clean folder, including a restart that kept the data.
- **Docker:** a multi-stage `Dockerfile` (Ubuntu 24.04, non-root user,
  database in a volume) and `docker-compose.yml`. GitHub Actions builds the
  image on every push. It starts the image with the admin from environment
  variables, uses the API, replaces the container and checks the data
  survived.
- **Secrets** live in a git-ignored `.env`/`server.env`; the guide covers
  HTTPS with a reverse proxy.

Guide: [deployment.md](deployment.md).

## 10. Limitations

- SQLite serialises writes. That is ideal for one college, but a very
  large deployment would move to PostgreSQL. Only the `Database` layer
  would change.
- Notifications are in-app only (no email).
- No recurring bookings; each session is booked separately.
- Times are the server's local time; there is no multi-time-zone support.

## 11. Future work

Email notifications · PDF reports (one more `ReportWriter` subclass) · QR
codes on equipment · recurring bookings · single sign-on with college
accounts · PostgreSQL option.

## 12. Conclusion

LabOps meets all six objectives. The C++ design is the core of the
product, not decoration: inheritance models the roles, templates remove
repeated data-access code, the STL drives the conflict and priority
algorithms, and exceptions carry business-rule violations to the user as
clear messages. The automated tests, CI and documented deployment make the
project maintainable and ready to run.

## References

1. Stroustrup, B. *The C++ Programming Language*, 4th ed. Addison-Wesley.
2. Crow C++ web framework: https://crowcpp.org
3. SQLite documentation: https://www.sqlite.org/docs.html
4. libsodium documentation (Argon2id): https://doc.libsodium.org
5. GoogleTest User's Guide: https://google.github.io/googletest/
6. OWASP Cheat Sheet Series (session management, CSRF, XSS): https://cheatsheetseries.owasp.org
7. RFC 4180: Common Format and MIME Type for CSV Files.
