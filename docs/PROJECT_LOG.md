# Project Log

The single record of what is done, what is pending and why things were
decided. Update it at the end of every work session.

## Phase status

| Phase | Scope | Status |
|---|---|---|
| 1 | Setup: architecture, folders, CMake, dependencies, health endpoint | ✅ done 2026-11-18 — builds with 0 warnings, 4/4 tests pass, `/api/health` verified in browser |
| 2a | Enums, `DateTime`, `TimeSlot`, exceptions, `User` hierarchy + factory | ✅ done 2026-11-18 — 45/45 tests pass, 0 compiler warnings |
| 2b | `PersistentEntity`, `Equipment`, `Lab`, `Booking`, `MaintenanceRequest`, `Notification`, `AuditLog`, conflict detection, `MaintenanceQueue`, CSV file I/O, 3 demos | ✅ done 2026-11-18 — 98/98 tests pass (also with `ctest -j 8`), 0 compiler warnings, all demos run |
| 3 | Database: schema.sql, seed.sql, Database/Statement/Transaction RAII, initializer, `Repository<T>` template + 7 repositories | ✅ done 2026-11-18. 141/141 tests pass (also with `-j 8`), 0 compiler warnings. Server creates and seeds `data/campus.db` on first start and keeps it on restart |
| 4a | libsodium, PasswordHasher, LoginThrottle, sessions, AuthenticationService, ApplicationContext, HTTP layer (security headers, JSON errors, validation), auth + user-management API | ✅ done 2026-12-10. 182/182 tests pass (also with `-j 8`), 0 compiler warnings. Verified over real HTTP (login 123 ms with Argon2id 64 MB) |
| 4b | Inventory, Lab, Booking, Maintenance, Notification services + 30 REST endpoints (39 in total) | ✅ done 2026-12-10. 231/231 tests pass (also with `-j 8`), 0 compiler warnings. Booking → approval → notification and maintenance flows verified on the live server |
| 5a | Design system, app shell, login/register, role dashboards (13 widgets), notifications, profile; ReportService summary + lab utilization, audit feed; request expiry | ✅ done 2026-12-10. 239/239 tests pass. Checked in a browser as admin, student, faculty and technician (book → approve flow), at desktop and phone width |
| 5b | Equipment, Labs (week schedule), Bookings, Maintenance and Users pages; permission-aware navigation; admin dialogs | ✅ done 2026-12-10. 240/240 tests pass. Every page checked in the browser as admin and student |
| 6 | Usage/maintenance/inventory reports, ReportWriter hierarchy (CSV + aligned text), ReportArchive (std::ofstream), 4 report + export endpoints, Analytics & reports page, Audit log page | ✅ done 2026-12-10. 253/253 tests pass, 0 warnings. Charts, export download, archive file and audit entry checked in the browser |
| 7 | Testing & debugging: authorization matrix (255 cases), robustness and injection tests, concurrency test, optimised-build test run, fresh-clone build, browser sweep of every page per role, security source scan, docs/testing.md | ✅ done 2026-12-10. 515/515 tests pass (Debug and Release), 0 warnings. 1 bug found and fixed |
| 8 | Production build and deployment (Windows release bundle, Dockerfile + compose, GitHub Actions CI with Docker persistence test), secrets via .env, final README with 12 screenshots and diagrams, deployment guide, rehearsed demo guide + demo-activity script, project report, résumé text, version 1.0.0 | ✅ done 2026-12-10. 516/516 tests. 1 bug found while rehearsing the demo and fixed |

## Six-week roadmap

| Week | Work | Done when |
|---|---|---|
| 1 | Phase 1 ✅ · Phase 2a: enums, `DateTime`, `TimeSlot`, `User` hierarchy, exceptions | unit tests for overlap + polymorphism pass |
| 2 | Phase 2b: `Equipment`, `Lab`, `Booking`, `MaintenanceRequest`, operators, templates, CSV I/O · Phase 3: schema, RAII DB wrappers, repositories | repository CRUD + FK tests pass |
| 3 | Phase 4: libsodium, AuthenticationService, sessions cookie, Equipment/Lab/Booking routes, BookingService conflict detection | curl tests for login, 401/403, 409 conflict |
| 4 | Phase 4/6: Maintenance + priority queue, notifications, audit log · Phase 5 starts: layout shell, login, dashboards | technician can process tickets in priority order |
| 5 | Phase 5: all management pages, analytics with Chart.js, CSV export | every page works for every role, no dead buttons |
| 6 | Phase 7 + 8: full tests, bug fixing, deployment, README, diagrams, screenshots, video, report | fresh clone builds and runs from README alone |

## Architectural decisions

See `docs/architecture.md` §5 (D1–D10). Additions:

- **2026-11-18 — Dependencies via CMake FetchContent.** No package manager
  needed; exact versions pinned (Crow 1.2.1, Asio 1.30.2, SQLite 3.49.1,
  GoogleTest 1.15.2). We define our own small targets instead of running the
  libraries' own CMake files, which keeps the build predictable.
- **2026-11-18 — CA bundle for downloads.** The WinLibs CMake has no trusted
  certificate list, so HTTPS downloads failed (`status_code: 60`). Fixed by
  pointing `CMAKE_TLS_CAINFO` at Git for Windows' CA bundle; verification
  stays ON.
- **2026-11-18 — Static linking on MinGW** so `crm_server.exe` runs without
  MinGW DLLs on the PATH.

- **2026-11-18 — Stay on SQLite (not MongoDB).** The data is relational,
  the brief requires FKs/SQL/ER diagram, booking conflict checks need simple
  transactions, and the MongoDB C++ driver is not supported with MinGW.
  The `Repository<T>` interface keeps a future storage swap possible.
- **2026-11-18 — `User` holds no password hash** (only the auth service and
  user repository see it), so user objects are safe to log/serialise.
- **2026-11-18 — Time ranges are half-open `[start, end)`.** Back-to-back
  bookings (10–12, 12–14) are allowed; tested in `TimeSlotTest`.
- **2026-11-18 — No `operator&&` overload** for overlap; it would lose
  short-circuit evaluation. `TimeSlot::overlaps()` is used instead.
- **2026-11-18 — Permission sets per role** (Student 5, Faculty 7,
  Technician 5, Admin all 16) live in each role class's `permissions()`.

- **2026-11-18 — `PersistentEntity` base class** holds the id for all eight
  saved classes (no duplicated id code); `User` now inherits from it.
- **2026-11-18 — Conflict detection uses peak concurrent usage** (sweep
  line, O(k log k)), not a plain sum of overlapping bookings, which would
  wrongly reject valid equipment requests. Lives in
  `services/ConflictDetection` as free functions, so it's testable without a database.
- **2026-11-18 — Booking model stores `resourceType + resourceId`**; the
  repository maps that to the `lab_id` / `equipment_id` columns.
- **2026-11-18 — CSV exports neutralise formula cells** (`=`, `+`, `-`, `@`)
  to prevent CSV injection when admins open reports in Excel. Line breaks
  inside fields become spaces (files are read line by line).
- **2026-11-18 — Equipment status transitions:** Damaged → Available is not
  allowed directly; it must go through Under Maintenance (a technician
  signs off the repair).

- **2026-11-18: One SQLite connection plus a recursive mutex.** Crow is
  multi-threaded, and a transaction belongs to the whole connection, so every
  repository call and `Transaction` holds `Database::lock()`. This is fine at
  campus scale. A connection pool would be the upgrade path.
- **2026-11-18: Transactions use SAVEPOINTs**, so they can be nested. A
  Transaction that is never committed rolls back in its destructor.
- **2026-11-18: Schema versioning with `PRAGMA user_version`** (currently 1).
  `schema.sql` runs only on an empty database, and newer versions are refused.
- **2026-11-18: Seed accounts have password hash `'!'`** (login disabled).
  Phase 4 adds a hashed way to set demo passwords. No plain-text passwords
  appear anywhere.
- **2026-11-18: `ConstraintViolationException` (409)** for UNIQUE/FK/CHECK
  failures. Phase 4 must map 500 `DatabaseException` messages to a generic
  text in API responses so SQL details never reach the browser.
- **2026-11-18: Users are deactivated, not deleted** (`ON DELETE RESTRICT`
  from bookings/maintenance/audit), so history is never lost.
- **2026-11-18: The `password_hash` column is outside `selectColumns()`**, so
  only `findCredentialsByEmail()` can read it.

- **2026-12-10: libsodium added** (the brief asks for a reputable
  password-hashing library). Windows/MinGW uses the official pre-built
  1.0.20 package from libsodium.org, pinned by SHA-256 in CMakeLists.txt.
  Linux/macOS use the system package (`libsodium-dev`).
- **2026-12-10: Argon2id at INTERACTIVE strength** (64 MB, ~0.1 s per
  hash). Tests use the minimum strength. Old/weak hashes are upgraded on
  the next successful login (`needsRehash`).
- **2026-12-10: Login hardening.** Wrong email and wrong password give the
  same message and the same timing (a dummy hash is checked for unknown
  emails). 5 failures in 15 min lock that email for 15 min (429). Every
  attempt is audited.
- **2026-12-10: Sessions.** 32 random bytes, kept in an `HttpOnly;
  SameSite=Strict` cookie, with only the SHA-256 stored. Default lifetime 8 h
  (`CRM_SESSION_HOURS`). Password change and deactivation end all sessions.
- **2026-12-10: CSRF defence.** SameSite=Strict cookie, and every
  request with a body must be `application/json`, which a plain cross-site
  HTML form cannot send.
- **2026-12-10: Security headers on every response** (CSP, nosniff,
  X-Frame-Options DENY, no-store for /api). The CSP forbids inline
  `<script>`/`style` attributes, so Phase 5 must keep all JS/CSS in files.
- **2026-12-10: Raw SQLite errors never reach the browser.** A
  ConstraintViolation coming from SQLite becomes a generic 409, and a
  DatabaseException becomes a generic 500 (details only in the server log).
- **2026-12-10: Route registration order.** Crow picks the FIRST registered
  route when two match, so the `/<path>` static catch-all is registered last.
- **2026-12-10: Demo / first-admin setup by environment variable only**
  (`CRM_DEMO_PASSWORD`, `CRM_ADMIN_EMAIL` + `CRM_ADMIN_PASSWORD`). This is not
  reachable through the API, and passwords are never printed or stored in plain text.
- **2026-12-10: Account management lives in AuthenticationService** (Module 1
  covers authentication *and* user management), to avoid an extra class.

- **2026-12-10: Staff bookings are approved automatically.** Student
  requests are PENDING until someone with APPROVE_BOOKINGS (faculty/admin)
  approves them. Nobody approves or rejects their own booking.
- **2026-12-10: Conflict check + insert run in ONE Transaction**, and
  approval re-checks availability inside a transaction, so simultaneous
  requests can't both take the last unit.
- **2026-12-10: Booking limits:** start in the future, at most 90 days
  ahead; equipment at most 3 days; labs within one day's opening hours;
  active bookings per role from the virtual `maxActiveBookings()`.
- **2026-12-10: Cancelling someone else's booking** requires
  VIEW_ALL_BOOKINGS (booking oversight, admins only). No new permission was
  added.
- **2026-12-10: Maintenance and equipment status.** A HIGH/CRITICAL report
  marks the item DAMAGED at once; accepting a ticket moves it to
  UNDER_MAINTENANCE; repaired → AVAILABLE only if no other ticket for it is
  open; unrepairable → RETIRED. Technicians can't take tickets already
  assigned to a colleague; admins can reassign.
- **2026-12-10: Times use the real clock in the API**, but every
  time-dependent service method takes `now` as a parameter (default
  `DateTime::now()`), so tests can use fixed dates.
- **2026-12-10: Approved bookings become COMPLETED lazily**, at the start of
  every booking list (`completeFinished`), so no background thread is needed.
- **2026-12-10: Windows `DELETE` macro.** `<windows.h>` defines `DELETE`, so
  routes use `crow::HTTPMethod::Delete`.
- **2026-12-10: Spec deviation.** Maintenance updates use action endpoints
  (`/accept`, `/assign`, `/start`, `/resolve`, `/escalate`) instead of one
  generic `PUT /api/maintenance/{id}`, so every state change has its own
  permission check and audit entry.

- **2026-12-10: Frontend without a framework.** ES modules, a tiny
  `h()` element builder and a CSS design system. Nothing is inserted with
  `innerHTML`, so user text can't become code (XSS).
- **2026-12-10: The dashboard is driven by the server.** `GET /api/auth/me`
  returns `dashboardWidgets()` (a C++ virtual function), and the page draws
  whichever widgets it gets from a JS registry.
- **2026-12-10: Numbers come from C++.** Dashboard counts and lab utilization
  are computed by ReportService; the browser only displays them.
- **2026-12-10: Chart.js 4.4.1** is loaded on demand from jsDelivr with
  Subresource Integrity (sha384), so a changed CDN file is refused.
- **2026-12-10: No Google Fonts**: a system font stack (works offline, and
  no third-party requests).
- **2026-12-10: Stale requests expire** (bug found while testing the UI).
  Pending requests whose start time passed are now CANCELLED with an
  "Expired" note and the requester is notified (`Booking::expire`,
  `BookingService::expireStaleRequests`).
- **2026-12-10: `labops:data-changed` event.** After any action, every
  widget and the unread counter reload.

- **2026-12-10: Lab schedules include COMPLETED bookings** (bug found in
  the browser: past bookings vanished once completed). The new
  `BookingRepository::findScheduled()` is used for display; conflict checks
  still use `findActiveOverlapping()` (pending + approved only).
- **2026-12-10: Wide content scrolls inside its card.** Grid items get
  `min-width: 0`, so tables and the 7-day schedule never make the whole page
  scroll sideways (found in the browser).
- **2026-12-10: Navigation follows permissions.** Menu items and whole
  sections are hidden when the role lacks the permission, and pages opened
  directly show a "no access" message. The server still enforces everything.

- **2026-12-10: One report table, many output formats.** Each report is
  built once as a `ReportTable` (data); an abstract `ReportWriter`
  (`CsvReportWriter`, `TextReportWriter`) is chosen at runtime by
  `?format=`. Adding PDF/Excel later only needs one more subclass.
- **2026-12-10: Exports are archived and audited.** Every download is also
  written to `data/reports/` with `std::ofstream` (`ReportArchive`, using the
  file name only, so there's no path traversal) and logged as `REPORT_EXPORTED`.
- **2026-12-10: Report definitions.** Utilization = approved + completed lab
  minutes inside the period ÷ opening minutes. Equipment usage = units × hours.
  Demand per day = requests starting that day, excluding rejected and
  cancelled. Average time to fix = tickets reported AND closed in the period.
- **2026-12-10: CSV follows RFC 4180** (CRLF line endings, quoted fields)
  so Excel opens it cleanly; formula cells are neutralised.

- **2026-12-10: Test the matrix, not just the happy path.** Instead of a few
  hand-picked permission tests, `test_authorization_matrix.cpp` lists every
  endpoint once with the roles allowed to use it, and a GoogleTest
  *parameterized* test (`TEST_P`) checks all 255 role × endpoint pairs.
  A new endpoint only needs one new line.
- **2026-12-10: Optimised builds are tested too.** The `release-tests`
  preset runs the whole suite with `-O3`; optimisation can expose bugs
  (uninitialised values, undefined behaviour) that Debug hides.
- **2026-12-10: Bug found by the robustness tests.** `GET /api/equipment?labId=99`
  returned `[]` for a lab that doesn't exist; it now returns 404 like every
  other unknown id.

- **2026-12-10: One program to deploy.** The C++ server also serves the
  website, so deploying "frontend and backend" is one executable plus two
  folders. Settings and secrets are environment variables (`AppConfig`),
  supplied from a git-ignored `server.env` / `.env` file.
- **2026-12-10: Docker verified by CI, not locally.** Docker isn't installed on
  the development PC, so GitHub Actions builds the image on every push and
  runs a smoke test that replaces the container and checks the data survived.
- **2026-12-10: Rehearse the demo for real.** Walking through the demo guide on a
  fresh database found a bug: a booking that had ended still counted towards
  the student's 3-booking limit, because statuses were refreshed only by list
  pages. `BookingService::create` now refreshes them before counting
  (regression test added). The guide was corrected to the real button names.

## Known issues / notes

- Windows has a 260-character path limit. Keep the project in a short path
  such as `C:\Projects\CampusResourceManager` or CMake warns about object
  file paths.

## Suggested commit messages

```
Phase 1:  chore: initialise CMake project with Crow, SQLite and GoogleTest
          feat(server): add /api/health endpoint and static frontend serving
          docs: add architecture, class, database and syllabus-mapping docs
Phase 2:  feat(models): add DateTime and TimeSlot value types with overlap check
          feat(models): add abstract User hierarchy with role permissions
          feat(exceptions): add AppException hierarchy with HTTP status codes
Phase 3:  feat(db): add schema.sql, seed.sql and RAII Database/Statement wrappers
          feat(repo): add generic Repository<T> and concrete repositories
```
