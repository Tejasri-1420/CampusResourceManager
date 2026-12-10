# Viva practice questions

Try to answer each question out loud **before** reading the answer. Then open the
file mentioned and point to the code. If you can do that for every question,
you can explain the whole project.

## The project

**1. What problem does LabOps solve?**
Paper registers for lab equipment lead to double bookings, broken equipment being
handed out again, and repairs in random order. LabOps checks booking conflicts,
takes broken items out of service, and orders repairs by urgency.

**2. Describe the architecture.**
Browser pages call a C++ server with JSON. `Server.cpp` maps URLs to services,
services hold the rules, repositories load and save objects, `Database` talks to SQLite.

**3. Why SQLite?**
It is one file with no separate server to install, it supports SQL with
constraints and foreign keys, and it is fast enough for one college.

## Unit I: classes and objects

**4. Show a constructor and destructor that matter.**
`Database`: the constructor opens the file, the destructor closes it. This is RAII:
the object's lifetime controls the resource, so we can't forget to close it.

**5. Why are `Database`'s copy constructor and `operator=` deleted?**
Two copies would share one connection and both would close it in their destructors.

**6. What is a static member? Where?**
`User::liveObjects_` is shared by all `User` objects and counts how many exist.
It is defined once in `User.cpp`. `AuthService::hashPassword` is a static function:
it doesn't need an object.

**7. Where is `friend` used and why?**
`operator<<` for `DateTime` isn't a member (its left side is a stream), but it needs
the private fields, so `DateTime` declares it a friend.

**8. Where is `this` used?**
`Ticket::operator++` changes the ticket and returns `*this`, so `++ticket` can be used in an expression.

**9. In what order are `LabOps`'s members created?**
In the order they are declared: database, repositories, services. That's why `db`
is declared before the repositories that need it.

## Unit II: overloading

**10. Give an example of function overloading.**
`InventoryService::add(const User&, const Equipment&)` and `add(const User&, const Lab&)`;
also `toJson()` in `Server.cpp` for `User`, `Resource`, `Booking` and `Ticket`.
The compiler picks the version from the argument types.

**11. Which operators did you overload?**
`DateTime`: `<`, `>`, `<=`, `==`, `!=`, `<<`. `Resource`: `!` (can't be booked).
`Ticket`: `++` prefix and postfix (escalate), `<` (priority order).

**12. Difference between `++t` and `t++` in your code?**
Prefix changes the ticket and returns it. Postfix (with the dummy `int` parameter)
copies the old value, changes the ticket, and returns the old copy.

**13. Where do you use dynamic memory?**
`makeUser()` creates a `Student`, `Faculty`, etc. with `std::make_shared` and returns a
`shared_ptr<User>`. The smart pointer deletes the object automatically.

## Unit III: inheritance and polymorphism

**14. Show multilevel inheritance.** `Person → User → Student`.

**15. What makes `User` abstract?**
Pure virtual functions `title()` and `maxActiveBookings()` (`= 0`). You can't create
a plain `User`; only its subclasses.

**16. Explain runtime polymorphism with your code.**
`BookingService::create` receives a `const User&`. It calls `user.needsApproval()`.
For a `Student` object it returns true, for `Faculty` false. Which function runs
is decided at run time by the real object type (through the virtual table).

**17. Why is `~Person()` virtual?**
Objects are deleted through base-class pointers (`shared_ptr<User>`). Without a virtual
destructor, only the base part would be destroyed.

**18. What does `protected` mean in `Resource`?**
`Equipment` and `Lab` can use `code_`, `units_` etc. directly, but other code can't.

**19. How does `Lab` change `Resource`'s behaviour?**
It overrides `canBeBookedBy()` to refuse users who need approval (students), and
`describe()` to show seats. Its constructor always sets units to 1.

## Unit IV: templates, STL, namespaces, casts

**20. Explain `Repository<T>`.**
A class template with the SELECT code written once. `BookingRepository` inherits
`Repository<Booking>` and only writes `fromRow()`. Without the template we'd repeat
the same code four times.

**21. A function template?**
`csvLine<T>(vector<T>)` joins numbers, strings or `DateTime`s into a CSV line (they all support `<<`).
`handle<Handler>()` runs any route lambda inside `try/catch`.

**22. Which STL containers and algorithms, and why?**
`vector` for lists; `map` for rows and sessions (token → user id);
`pair` for (time, +/-quantity) events; `priority_queue` for the repair queue;
`sort` and `max` in the conflict check; `any_of` in the password rules.

**23. How does the priority queue know the order?**
It uses `Ticket::operator<`. "Less" means lower priority or, for the same priority,
newer. So the top is the highest priority and oldest ticket.

**24. Which casts and why?**
`static_cast` between `Priority` and `int`; `dynamic_cast` in `ResourceRepository::add`
to check if a `Resource` is really `Equipment` or `Lab`; `reinterpret_cast` for SQLite's
`unsigned char*` text.

**25. Why a namespace?** All our code is in `labops`, so names like `Status` or `User`
can't clash with names from libraries.

## Unit V: I/O, files, exceptions

**26. Where is file input? File output?**
Input: `InventoryService::importCsv` reads `resources.csv` with `ifstream` and `getline`.
Output: `ReportService::exportReport` saves reports with `ofstream`.

**27. Where is formatted output?**
`operator<<` for `DateTime` uses `setw(2)` and `setfill('0')` (so 9:05 prints `09:05`);
the summary report uses `left`, `right` and `setw` for columns.

**28. Explain your exception hierarchy.**
`AppError` (from `std::runtime_error`) holds an HTTP status. `ValidationError` 400,
`LoginError` 401, `PermissionError` 403, `NotFoundError` 404, `ConflictError` 409.
`handle()` catches `AppError&` and sends the message and code to the browser.

**29. Where do you rethrow?**
`importCsv` catches any exception, prints which line was bad, then `throw;` passes the
same exception on to the caller.

**30. Why catch by reference (`const AppError&`)?**
No copy is made, and the real subclass is kept (no slicing), so `httpStatus()` is right.

## The algorithm and safety

**31. Walk through the conflict check with an example.**
(See docs/explanation.md, section 4.) 20 multimeters; 18 booked 14:00-16:00. A request
for 5 at 15:00-17:00: peak of the overlapping bookings is 18, 18 + 5 > 20 → refused,
"Only 2 of 20 unit(s) are free".

**32. Why not just add up all overlapping bookings?**
Two bookings can both overlap the request without overlapping each other
(10-12 and 12-14 against 11-13). Adding them would refuse a valid request.

**33. What if two students book the last unit at the same moment?**
`create()` locks a mutex around "check + insert", so the second one sees the first
booking and is refused.

**34. How are passwords stored?**
As Argon2id hashes with a random salt (libsodium). The real password is never stored.

**35. A student edits the page to show the Approve button. What happens?**
The server still refuses: `BookingService::approve` checks `canApprove()` and throws
`PermissionError` (403). The browser is never trusted.

**36. How do you stop SQL injection?**
All values go through `?` placeholders (`sqlite3_bind_text`), never pasted into SQL.

**37. How did you test it?**
41 GoogleTest tests. Model tests need no database; service tests use a fresh
in-memory SQLite database each time, so they don't affect each other.

## Limitations (be honest about these)

- Logins are kept in memory, so restarting the server logs everyone out.
- No email notifications; users check the website.
- The server must run from the folder it was built in (it finds `frontend/` and `database/` through the build).
- One SQLite file is fine for one college, not for thousands of users at once.
