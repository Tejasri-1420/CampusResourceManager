# Project Log

What is done, and why things were decided.

## History

| Date | Version | What |
|---|---|---|
| 2026-11-18 to 2026-12-10 | 1.0.0 | Full version built in 8 phases (about 11,000 lines of C++, 46 endpoints, 516 tests, Docker, CI). Kept on the `main` branch and the `v1.0.0` tag. |
| 2026-12-11 | 2.0.0 | **Simplified version** on the `simple` branch: the same idea, rewritten small enough to explain every line in a viva. About 1,750 lines of C++, 23 endpoints, 41 tests. |

## Simplified version (2.0.0): what was kept

- 4 roles through a `User` class hierarchy with virtual functions
- Equipment and labs through a `Resource` hierarchy
- Booking with conflict detection (peak usage), the student limit and the lab rule
- Faculty approval and rejection with a reason
- Problem reports, a priority-queue repair queue, escalate (`operator++`), resolve
- Admin: add equipment, labs and users; CSV and text reports saved to files
- Argon2id password hashing, HttpOnly session cookie, server-side permission checks
- Every syllabus unit (see the table in README.md)

## What was removed, and why

| Removed | Why |
|---|---|
| Notifications, audit log, analytics charts, lab week schedule, profile page | Extra features; not needed to show OOP |
| Login throttling, security headers, CSP, JSON-only CSRF rule, session expiry | Advanced security, hard to explain; the simple version keeps hashing, HttpOnly + SameSite cookies and server checks |
| Docker, GitHub Actions CI, Windows release bundle, environment-file configuration | Deployment tooling, beyond the course |
| Transactions with savepoints, schema versioning, 8 tables | 4 tables and one mutex per service are enough |
| 475 of the 516 tests (authorization matrix, robustness, concurrency) | 41 focused tests cover every rule |

All of this is still in the full version (`main` branch, tag `v1.0.0`).

## Decisions in the simplified version

- **2026-12-11: One `resources` table for equipment and labs**, with a `kind`
  column. In C++ they are `Equipment` and `Lab` objects (subclasses of `Resource`).
  A lab has `units = 1` (the whole room).
- **2026-12-11: SQL views (`booking_view`, `ticket_view`)** add display names, so the
  repositories need no JOINs.
- **2026-12-11: Booking statuses are PENDING, APPROVED, REJECTED, CANCELLED.**
  "Finished" is not stored; a booking whose end time has passed simply doesn't
  count as active. This avoids the stale-status bug found in version 1.0.
- **2026-12-11: Sessions in memory** (`std::map` token → user id). Simple; the
  downside is that a restart logs everyone out.
- **2026-12-11: Demo accounts are created on the first run** with password
  `Campus2026`, and the equipment list is read from `database/resources.csv`
  (shows file input).
- **2026-12-11: The program finds its folders through `LABOPS_SOURCE_DIR`**, set
  by CMake. It must be run on the computer where it was built.

## Checks done for 2.0.0 (2026-12-11)

- Builds with `-Wall -Wextra` and no warnings; 41/41 tests pass.
- Checked in a browser on a fresh database, as each role: login, dashboard, a
  student refused a whole lab, booking 18 multimeters, a second student refused
  ("Only 2 of 20 unit(s) ... are free"), a critical report taking the oscilloscope out of
  service, faculty approve and reject, technician take-next / resolve / escalate,
  admin add user, add lab, duplicate code refused, all three reports downloaded and
  saved, 401 when logged out, 403 for a student on admin URLs, 400 for bad JSON,
  404 for a `..` path. No script errors in the browser console.

## Known issues / notes

- Windows has a 260-character path limit. Keep the project in a short path
  such as `C:\Projects\LabOps`.
