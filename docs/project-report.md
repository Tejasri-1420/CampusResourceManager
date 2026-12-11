# Project Report

## LabOps: Campus Resource & Lab Operations Manager

**Course:** IT23304 Object Oriented Programming (major project) · **Version:** 2.0.0

## Abstract

LabOps is a web application that manages a college's lab equipment and labs.
Students request equipment, faculty approve the requests, anyone can report a
broken item, and technicians repair items in order of urgency. The server is
written in C++17 with object-oriented design, using the Crow web framework and
an SQLite database. The user interface is plain HTML, CSS and JavaScript. The
project has 23 web endpoints, 4 database tables and 41 automated tests, and it
uses all five units of the syllabus.

## 1. Introduction

Lab equipment is expensive and shared by many students. In most colleges it is
managed with a paper register. LabOps puts the rules into a program, so the
computer checks them instead of a person.

## 2. Problem statement

| Problem today | Result |
|---|---|
| Bookings written in a register | Two groups arrive for the same equipment |
| Damage reported by word of mouth | Broken equipment is handed out again |
| Repairs done in random order | Urgent faults wait behind small ones |
| No records | Nobody knows how equipment is used |

## 3. Objectives

1. Let students and staff book equipment and labs without double booking.
2. Let faculty approve or reject student requests.
3. Take reported broken items out of service and give technicians a priority queue.
4. Let the admin manage equipment, labs and users, and download reports.
5. Check every permission on the server.
6. Use all five OOP syllabus units in real code.

## 4. Requirements

| Role | What they can do |
|---|---|
| Student | Sign up, view items, request equipment, cancel, report problems |
| Faculty | Student features, plus booking whole labs (approved at once) and approving or rejecting requests |
| Technician | View the repair queue, take the next ticket, accept, escalate, resolve |
| Admin | Everything, plus adding equipment, labs and users, and downloading reports |

**Non-functional requirements:** passwords stored safely, a clear error message
for every mistake, and automated tests.

## 5. Design

**Architecture (layers):**

```
Browser pages → Server.cpp (routes) → Services (rules) → Repositories (load/save) → Database (SQLite)
```

**Class design:**

- `Person → User → Student / Faculty / Technician / Admin`. `User` is abstract,
  and each role answers `needsApproval()`, `canApprove()`, `canRepair()`,
  `canManage()` and `maxActiveBookings()` in its own way.
- `Resource → Equipment / Lab`. `Lab` overrides `canBeBookedBy()` so students
  cannot book a whole lab.
- `Repository<T>` is a class template, inherited by `UserRepository`,
  `ResourceRepository`, `BookingRepository` and `TicketRepository`.
- `AppError → ValidationError (400), LoginError (401), PermissionError (403),
  NotFoundError (404), ConflictError (409)`.
- `LabOps` holds the database, the repositories and the services (composition).

**Database:** 4 tables (`users`, `resources`, `bookings`, `tickets`) and 2 views
(`booking_view`, `ticket_view`). Equipment and labs share the `resources` table,
with a `kind` column that says which one a row is. See
[database/schema.sql](../database/schema.sql).

## 6. Implementation highlights

**Conflict detection.** Each overlapping booking becomes two events: +quantity
at its start and −quantity at its end. The events are sorted by time, with ends
before starts at the same minute. Adding them up in order gives the peak number
of units in use at any moment. A request is refused if
`peak + requested > total units`. The check and the save run while a mutex is
locked, so two people can't take the last unit at the same moment.

Example: there are 20 multimeters and 18 are booked from 14:00 to 16:00. A
request for 5 from 15:00 to 17:00 is refused with "Only 2 of 20 unit(s) of
Digital Multimeter are free…".

**Repair queue.** Unresolved tickets go into a `std::priority_queue<Ticket>`.
`Ticket::operator<` puts the highest priority first, and the oldest first when
priorities are equal. A High or Critical report marks the item DAMAGED.
Resolving the ticket sets the item back to AVAILABLE, or to RETIRED if it can't
be repaired. `++ticket` escalates the priority one level.

**Security.**

- Passwords are hashed with Argon2id (libsodium).
- The session token is random and kept in an HttpOnly, SameSite=Strict cookie.
- Every service function checks the user's role.
- SQL uses `?` placeholders, which prevents SQL injection.
- Pages insert text with `textContent`, never `innerHTML`, so typed text can't
  run as code.

**Files.**

- The equipment list is read from `database/resources.csv` with `ifstream`.
- Reports (two CSV files and a text summary) are saved with `ofstream`. The text
  summary lines up its columns with `setw`.

## 7. Use of the syllabus

| Unit | Used in |
|---|---|
| I | Classes and objects; constructors and destructors (`Database` uses RAII); a static member (`User::liveObjects`); `friend operator<<`; `this` (in `Ticket::operator++`); composition (`LabOps`) |
| II | Function overloading (`InventoryService::add`, `toJson`); operator overloading (`DateTime`, `Resource::operator!`, `Ticket::operator++`/`operator<`); dynamic memory (`makeUser` with `make_shared`) |
| III | Multilevel and hierarchical inheritance; virtual and pure virtual functions; abstract classes; `protected` members |
| IV | Class template `Repository<T>`; function templates (`csvLine`, `toJsonList`, `handle`); STL (`vector`, `map`, `pair`, `priority_queue`, `sort`, `any_of`); a namespace; `static_cast`, `dynamic_cast` and `reinterpret_cast` |
| V | Formatted output (`setw`, `setfill`); file input and output; a user-defined exception hierarchy; rethrowing with `throw;` |

## 8. Testing and results

| Check | Result |
|---|---|
| Automated tests (GoogleTest) | 41, all passing |
| Compiler warnings (`-Wall -Wextra`) | 0 |
| Browser test as every role on a fresh database | All features worked |
| Security checks | 401 when logged out, 403 for a student on admin pages, 400 for bad input, 404 for a `..` path |

The tests cover dates (including leap years), role behaviour, conflicts,
back-to-back bookings, the booking limit, approvals, repairs, logins,
permissions and report files. Every service test uses a new in-memory database.

## 9. Limitations

- Logins are kept in memory, so restarting the server logs everyone out.
- There are no email notifications.
- The program must run on the computer where it was built.
- SQLite suits one college, not very heavy use.

## 10. Future work

Email notifications, recurring weekly bookings, a calendar view, QR codes on
equipment, and logins that survive a restart.

## 11. Conclusion

LabOps meets its objectives. Object-oriented design is central to it:

- inheritance models the roles and the resources;
- a template removes repeated database code;
- the STL drives the conflict check and the repair queue;
- exceptions carry rule violations to the user as clear messages.

## References

1. Stroustrup, B. *The C++ Programming Language*.
2. Crow documentation: https://crowcpp.org
3. SQLite documentation: https://www.sqlite.org/docs.html
4. libsodium documentation: https://doc.libsodium.org
5. GoogleTest User's Guide: https://google.github.io/googletest/
