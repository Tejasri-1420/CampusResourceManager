# Demonstration guide

A script for a **7-8 minute video** (or a live viva demo) that shows every
module, all four roles and the C++ behind them. Each scene lists **what to
click** and **what to say**. Rehearse it once; the whole demo needs no typing
except a few form fields.

Every step below was rehearsed on a fresh demo database on 10 Dec 2026 and
behaved as described. The rehearsal also found and fixed a real bug: finished
bookings counted towards a student's 3-booking limit.

## Before recording (5 minutes)

1. Build the project (`cmake --preset dev` and `cmake --build --preset dev`).
2. Start from a **fresh demo database**. Stop the server, rename or delete
   the `data` folder, then:

   ```powershell
   $env:CRM_SEED_DEMO = "1"; $env:CRM_DEMO_PASSWORD = "Campus2026"; .\build\dev\bin\crm_server.exe
   ```

3. In a **second** PowerShell window, add upcoming bookings and problem
   reports (the seed data's own bookings are in November 2026):

   ```powershell
   .\scripts\add-demo-activity.ps1 -Password Campus2026
   ```

4. Browser: a private window at 100 % zoom, about 1440 × 900, with only one
   tab. Screen recorder: **Xbox Game Bar** (`Win + Alt + R`) or **OBS Studio**.
5. Keep VS Code open on `backend/src/services/ConflictDetection.cpp` and
   `backend/include/models/User.hpp` for scene 8.

Demo accounts (password `Campus2026`):

| Role | Email |
|---|---|
| Student | `asha.raman@campus.edu` |
| Faculty | `meena.iyer@campus.edu` |
| Technician | `suresh.babu@campus.edu` |
| Admin | `admin@campus.edu` |

---

## Scene 1: The problem and the product (0:00-0:40)

**Show:** the login page.

**Say:** "Colleges manage labs and equipment with registers and
spreadsheets, which leads to double bookings, damaged equipment being issued
and slow repairs. LabOps puts this in one web application with four roles.
The backend is object-oriented C++17 with SQLite; the frontend is HTML, CSS
and JavaScript."

## Scene 2: Student books equipment (0:40-1:50)

1. Log in as **Asha (student)**. Point at the dashboard: available
   equipment, *My upcoming bookings* (pending), *My problem reports*.
2. **Equipment** → search `multi` → **Book** on *Digital Multimeter*.
   Keep tomorrow's date, set 14:00-15:00 and quantity **20** →
   **Request booking**.
   → Refused: *"Only 18 of 20 unit(s) are free during … but 20 were
   requested"* (Asha already asked for 2 at that time).
3. Change the quantity to **2** → **Request booking** → *Request sent*.

**Say:** "The C++ server checks for conflicts with a sweep-line algorithm. It
finds the peak number of units in use during the slot, not just the overlaps,
and runs the check and the save in one transaction, so two people can't get
the last unit."

## Scene 3: Student reports damage (1:50-2:20)

1. Dashboard → **Report a problem** → *Digital Oscilloscope*, priority
   **Critical**, "Screen is blank" → submit.
2. Open **Equipment**: the oscilloscope now shows as out of service and can't
   be booked.

**Say:** "A serious report takes the item out of service automatically, so
nobody is issued broken equipment."

## Scene 4: Faculty approves (2:20-3:20)

1. Log out → log in as **Dr. Meena Iyer (faculty)**. The bell shows new
   notifications.
2. **Bookings** → **Waiting for approval** tab: the students' requests.
3. Click **Approve** on **Divya's Digital Oscilloscope** request.
   → Refused: *"Digital Oscilloscope is DAMAGED and cannot be booked"*.
   **Say:** "Approval re-checks everything. The oscilloscope was reported
   broken a minute ago, so it can't be approved any more."
4. Click **Reject** on that same request, reason "The oscilloscope is out of
   service for repair" → **Reject request**. Divya is notified with the reason.
5. **Approve** Asha's multimeter request (14:00-15:00) → *Approved*.
6. **Laboratories** → **Schedule** on CSL-101: the week view with Meena's
   reservation. Then **Reserve** on **ECL-201** and keep tomorrow 10:00-12:00
   → **Reserve**: faculty bookings are approved immediately.

**Say:** "Students can't book labs and can't approve anything. That isn't
just a hidden button: the server checks a permission on every request.
Each role is a C++ subclass of `User` that overrides `permissions()`."

## Scene 5: Technician repairs (3:20-4:20)

1. Log in as **Suresh (technician)** → **Maintenance**.
   The *Open queue* is sorted **Critical → High → Medium → Low**. Two tickets
   are Critical: the 3D printer (reported 17 Nov) and Asha's oscilloscope.

   **Say:** "Within one priority, the oldest ticket comes first, so
   *Take next ticket* would give me the 3D printer. The queue is a
   `std::priority_queue` inside a `MaintenanceQueue` class (private
   inheritance)."
2. Click **Accept** on the **Digital Oscilloscope** row.
3. **My work** tab → **Start** on the oscilloscope. The rows re-sort, so
   it moves to the top.
4. **Close** on the oscilloscope row → *Outcome: Repaired* → *Work done:*
   "Replaced the display ribbon cable" → **Close ticket**.
5. **Equipment**: the oscilloscope is available again (6 of 6 free).

**Say:** "Escalating a ticket (the **Escalate** button) uses an overloaded
`++` operator on `MaintenanceRequest`."

## Scene 6: Admin analytics, reports and audit (4:20-5:50)

1. Log in as **admin** → dashboard overview tiles.
2. **Analytics & reports** → click **90 days**: demand per day, request
   outcomes, lab utilization, technician workload.
3. Next to *Inventory by category* click **CSV** → open the file in Excel.
   Click **TXT** → open it in Notepad: the columns are aligned.

   **Say:** "Both files come from the same report data. `ReportWriter` is an
   abstract class, and the CSV or text subclass is chosen at runtime. The
   text version uses `setw` and `setprecision`."
4. **Audit log**: everything from this demo is there: logins, the
   approval, the rejection, the repair, the export.

   **Say:** "The audit log can't be edited, not even by the admin. The C++
   repository has no update or delete, and database triggers block it too."
5. **Users** → **Add user** → create a technician account.

## Scene 7: Security in one minute (5:50-6:30)

1. Log out, then open `http://localhost:8080/api/users` in the address bar
   → a JSON **401** error.
2. Log in as Asha and open `/api/users` → **403 Forbidden**.

**Say:** "Passwords are hashed with Argon2id; the login cookie can't be read
by JavaScript; every SQL query is parameterised; and 255 automated tests
call every endpoint as every role."

## Scene 8: The C++ and the tests (6:30-7:40)

1. VS Code: `User.hpp`: the abstract base class with pure virtual
   functions; then `Student.hpp`: the override.
2. `ConflictDetection.cpp`: the sweep-line function (~20 lines).
3. Terminal:

   ```powershell
   ctest --preset dev -j 8
   ```

   → `100% tests passed out of 515`.
4. Open [docs/oop-syllabus-mapping.md](oop-syllabus-mapping.md) briefly:
   "Every syllabus unit is mapped to real code and to the test that proves it."

## Scene 9: Close (7:40-8:00)

**Say:** "LabOps runs from a single executable, or in Docker, with the database
on persistent storage. Everything is on GitHub with documentation, diagrams
and continuous integration. Thank you."

---

## Viva questions to be ready for

| Question | Short answer | Where |
|---|---|---|
| Where is runtime polymorphism? | `User::permissions()` (4 overrides) and `ReportWriter::write()` (CSV/Text), called through base-class pointers | `models/User.hpp`, `services/ReportWriter.hpp` |
| Why private inheritance for `MaintenanceQueue`? | It *uses* a priority queue but must not expose `push` on raw data or `top` without rules: "implemented in terms of", not "is a" | `services/MaintenanceQueue.hpp` |
| Why protected inheritance for `AppendOnlyRepository`? | It reuses `Repository<T>` but hides `update`/`remove`, so audit entries can't be changed | `repositories/Repository.hpp` |
| How does conflict detection work? | Sort start/end events; walk through them adding/removing units; the running maximum is the peak usage | `services/ConflictDetection.cpp` |
| Why are two simultaneous bookings safe? | Check + insert inside one SQLite transaction guarded by a mutex; tested with 10 threads | `test_robustness.cpp` |
| How are passwords stored? | Argon2id hash with a random salt (libsodium), never the password | `security/PasswordHasher.cpp` |
| What does RAII give you here? | `Database`, `Statement`, `Transaction` free SQLite resources and roll back automatically, even when an exception is thrown | `database/` |
| How do exceptions reach the browser? | Services throw `AppException` subclasses; `guarded()` turns each type into an HTTP status + JSON error | `routes/Http.hpp` |
