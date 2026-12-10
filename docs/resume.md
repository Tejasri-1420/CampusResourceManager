# Résumé project description

Every statement below is implemented and verified by tests or CI in this
repository. Pick the version that fits the space you have.

## One line (for a projects list)

**LabOps: Campus Lab & Equipment Manager** | C++17, Crow, SQLite, JavaScript ·
Full-stack booking and maintenance platform with conflict detection,
4-role authorization and 516 automated tests.

## Résumé bullets (3-4 lines)

**LabOps: Campus Resource & Lab Operations Manager** | *C++17, Crow (REST), SQLite, GoogleTest, HTML/CSS/JS, Docker*
[github.com/Tejasri-1420/CampusResourceManager](https://github.com/Tejasri-1420/CampusResourceManager)

- Built a full-stack lab-booking and maintenance platform with a **C++17 REST
  backend (46 endpoints)** and a responsive JavaScript frontend for four roles
  (student, faculty, technician, admin).
- Designed an **OOP architecture** with an abstract `User` hierarchy using
  **runtime polymorphism** for role-based permissions, a generic
  `Repository<T>` **class template**, and an abstract report-writer hierarchy
  (CSV/text).
- Implemented **booking conflict detection** with a sweep-line algorithm over
  STL containers that computes peak concurrent usage, made safe under
  concurrent requests with **SQLite transactions** (verified with a 10-thread test).
- Secured the API with **Argon2id password hashing**, HttpOnly session cookies
  and **server-side role-based authorization**, verified by a 255-case
  role × endpoint test matrix (516 GoogleTest tests in total, run on Windows and
  Linux CI).

## Short paragraph (LinkedIn / portfolio)

LabOps replaces paper registers for college laboratories. Students and
faculty book equipment and labs without double bookings, faculty approve
requests, technicians work through a priority-ordered repair queue, and
admins get utilization analytics, CSV reports and a tamper-proof audit log.
I built the backend in object-oriented C++17 (Crow + SQLite) using
inheritance, runtime polymorphism, templates, the STL and exception
handling. The project has 516 automated tests, GitHub Actions CI and a
Docker deployment.

## Interview talking points

| Topic | What to say |
|---|---|
| Hardest problem | Partial-quantity conflicts: 3 overlapping bookings of 1 projector each are fine if 3 exist. Summing overlaps is wrong; the sweep-line computes the true peak |
| A bug you found | Rehearsing the demo, a student was refused for having "3 active bookings" when one had already finished. Statuses were only refreshed when a list page loaded. I wrote a failing test, then refreshed statuses before counting |
| Why C++ for a web app | It was the course requirement, and keeping all rules in C++ made them unit-testable without HTTP |
| Security choices | Argon2id with libsodium; only a SHA-256 of the session token is stored; the JSON content type is required for writes (CSRF); strict CSP and no `innerHTML` (XSS) |
| Testing | GoogleTest: unit, database, service and API layers; a parameterised authorization matrix; hostile-input and concurrency tests; CI on Linux |
