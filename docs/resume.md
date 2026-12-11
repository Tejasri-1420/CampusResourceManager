# Résumé text

## One line (for a project list)

LabOps: Campus Lab Equipment Manager | C++17, Crow, SQLite, JavaScript. A web
app for booking lab equipment, with conflict detection and role-based access.

## Bullet points

**LabOps: Campus Resource & Lab Operations Manager** | *C++17, Crow (REST API), SQLite, GoogleTest, HTML/CSS/JavaScript*

- Built a web application for booking college lab equipment, used by four roles:
  student, faculty, technician and admin. It has a C++17 server with 23 REST
  endpoints and a plain JavaScript interface.
- Designed the program with object-oriented principles: an abstract `User`
  class hierarchy using runtime polymorphism for role permissions, a generic
  `Repository<T>` class template for database access, and a custom exception
  hierarchy.
- Implemented booking conflict detection with a sweep-line algorithm that finds
  peak usage. It refuses requests that would book more units than exist.
- Built a repair queue ordered by priority using `std::priority_queue` and
  operator overloading, and protected logins with Argon2id password hashing and
  server-side permission checks. The project has 41 unit tests.

## Interview talking points

- **Hardest part:** conflict checking. Simply adding up overlapping bookings is
  wrong; you need the peak at any one moment.
- **Why polymorphism:** the booking code asks `user.needsApproval()` and never
  checks the role by name, so a new role needs only one new class.
- **Security:** passwords are hashed, the cookie is HttpOnly, and the server
  checks every permission because the browser is never trusted.
