# How LabOps works, file by file

Read this in order. After each section, open the file and find what is described.

## 1. What happens when you click "Request booking"

1. `resources.html` reads the form and calls `api("POST", "/api/bookings", {...})` (in `common.js`).
2. The browser sends the JSON and the `session` cookie to the C++ server.
3. `Server.cpp`: the `/api/bookings` route finds the logged-in user (`currentUser`),
   reads the fields, and calls `app.booking.create(...)`.
4. `BookingService::create` checks the rules. If one fails it **throws** an exception, e.g. `ConflictError`.
5. If all is fine, `BookingRepository::add` runs an `INSERT` through `Database::execute`.
6. `handle()` in `Server.cpp` turns the result into JSON (status 201), or the exception
   into `{"error": "..."}` with the exception's status code (e.g. 409).
7. The page shows the message.

Every feature follows the same path: **page → route → service → repository → database**.

## 2. The models (backend/include)

| File | What it is |
|---|---|
| `DateTime.hpp/.cpp` | A date and time to the minute. `parse("2026-12-11 14:00")` checks the date is real (leap years too). Operators `<`, `==`, `<<` let us compare and print times. |
| `User.hpp/.cpp` | `Person` → `User` → `Student`, `Faculty`, `Technician`, `Admin`. `User` is **abstract** (it has pure virtual functions). Each subclass answers questions like `needsApproval()` and `maxActiveBookings()` its own way. `makeUser()` builds the right subclass from a role. |
| `Resource.hpp/.cpp` | `Resource` → `Equipment` and `Lab`. A lab is always 1 unit (the whole room). `Lab` overrides `canBeBookedBy()` so students can't book labs. `!item` is true when the item can't be booked. |
| `Booking.hpp` | A struct: who, what, how many, from, to, status. `overlaps()` checks if two time ranges meet. |
| `Ticket.hpp` | A repair ticket. `++ticket` raises the priority. `operator<` decides the order in the priority queue. |
| `Errors.hpp` | `AppError` and its subclasses. Each one carries an HTTP status code (400, 401, 403, 404, 409). |

**Why polymorphism here?** `BookingService` never asks "is this a student?". It asks
`user.needsApproval()`. If the college adds a new role, we add one class and the
booking code doesn't change.

## 3. Saving and loading (Database, Repository)

- `Database` wraps the SQLite C library. The constructor opens the file and the
  destructor closes it (**RAII**). `query()` returns rows as `map<column, value>`.
  The `?` placeholders keep user input out of the SQL text, which stops **SQL injection**.
  A `mutex` makes sure only one thread uses the connection at a time.
- `Repository<T>` is a **class template**. It has the SELECT code (`findWhere`,
  `findById`, `countWhere`) once. Each repository inherits it and only writes
  `fromRow()`, which turns a row into a `User`, `Resource`, `Booking` or `Ticket`.
- `booking_view` and `ticket_view` in `schema.sql` are SQL views that add names
  (e.g. the student's name), so the C++ code needs no JOINs.

## 4. The rules (services)

### BookingService: conflict detection

The question is: "if I add this booking, will more units be in use at some moment than exist?"

`peakUsage()` answers it for the bookings that overlap the requested time:

```
Booking A 10:00-12:00, 1 unit     events: 10:00 +1, 12:00 -1
Booking B 11:00-13:00, 1 unit             11:00 +1, 13:00 -1
Sorted:  10:00 +1 → 1 in use
         11:00 +1 → 2 in use   ← peak
         12:00 -1 → 1
         13:00 -1 → 0
```

If `peak + requested > units`, the request is refused. Simply adding up all
overlapping bookings would be wrong: A and a booking from 12:00 to 14:00 never
meet, so they shouldn't both count. At the same minute, ends are processed before
starts, so 10:00-12:00 and 12:00-14:00 don't clash.

The check and the insert happen while a `mutex` is locked, so two people can't
both get the last unit at the same moment.

Other rules in `create()`: end after start, not in the past, quantity 1..units,
item must be AVAILABLE, labs only for staff, and the limit of active bookings
(only bookings that haven't ended yet count).

### MaintenanceService: the repair queue

`queue()` puts all unresolved tickets into a `std::priority_queue<Ticket>`.
It always gives back the "largest" ticket first, and `Ticket::operator<` defines
"largest" as highest priority, then oldest. `takeNext()` accepts the first open one.

HIGH or CRITICAL reports mark the item DAMAGED. `resolve()` sets it back to
AVAILABLE (repaired) or RETIRED (can't be repaired).

### AuthService: logins

- Passwords are never stored. `hashPassword()` uses **Argon2id** from libsodium,
  which adds a random salt, so two users with the same password get different hashes.
- `login()` makes a random 64-character token, remembers `token → user id` in a
  `std::map`, and the server sends it in an **HttpOnly** cookie (page scripts can't read it).
  `SameSite=Strict` means other websites can't make the browser send it.
- Logins are kept in memory, so restarting the server logs everyone out.

### InventoryService and ReportService

- `importCsv()` reads `database/resources.csv` line by line with `ifstream`. If a line is
  bad it prints which line, then **rethrows** the exception with `throw;`.
- `exportReport()` builds CSV or a text table (`setw` lines up the columns), sends it to
  the browser and also saves a copy with `ofstream` in `data/reports/`.

## 5. The web server (Server.cpp, main.cpp)

- `CROW_ROUTE(server, "/api/...")` connects a URL to a lambda function.
- `handle()` is a function template that runs the lambda inside `try/catch`.
  A mistake in one request returns an error message and never stops the server.
- `toJson()` is overloaded for each type; `toJsonList()` is a template for lists.
- Any URL that isn't `/api/...` is a file from `frontend/` (`sendFile`). Paths with
  `..` are refused so nobody can read files outside that folder.
- `main.cpp` creates `LabOps` (database + repositories + services), adds the demo data
  on the first run and starts the server.

## 6. The website (frontend)

- `common.js` has the helpers every page uses: `api()` (calls the server),
  `startPage()` (checks login and draws the menu), `fillTable()`, `showMessage()`.
- Text is always put on the page with `textContent`, never `innerHTML`, so a name
  like `<script>` is shown as text instead of running.
- Hiding a button in the browser is only for convenience. The real permission check is in C++.

## 7. Tests (backend/tests)

- `test_models.cpp`: the classes on their own (no database).
- `test_services.cpp`: every rule, each test with a fresh `:memory:` database.
- Run with `ctest --preset dev`.

## Try these changes yourself (good practice before the viva)

1. Change the student booking limit from 3 to 2. Which file? Which test fails, and why?
2. Add a new role `LabAssistant` who can repair but has a limit of 2 bookings.
3. Add a "Location" column to the bookings CSV report.
4. Make the conflict message also say how many units were requested.
