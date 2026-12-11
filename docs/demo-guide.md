# Demo guide (about 6 minutes)

## Before recording

1. Stop the server.
2. Delete `data/labops.db` so the data is fresh.
3. Run `.\build\bin\labops.exe` and open `http://localhost:8080`.

Every demo account uses the password `Campus2026`.

## Scene 1: Introduction (30 seconds)

Show the login page. Say: "LabOps replaces the paper lab register. It has four
roles, and every rule is checked by the C++ server."

## Scene 2: Student books equipment (1 minute)

Log in as `asha@campus.edu`.

1. Show the Dashboard.
2. Open **Equipment & labs**.
3. In **Book something**, choose **Electronics Lab** and click **Request booking**.
   The page shows *"Only staff can book a whole lab"*.
   Say: "That's polymorphism: `Lab` overrides `canBeBookedBy()`."
4. Choose **Digital Multimeter**, quantity **18**, tomorrow, **14:00–16:00**,
   purpose "Sensor readings", then **Request booking**.
   The page shows *"Booking #1 saved: waiting for approval"*.
5. **Log out.**

## Scene 3: Conflict detection (1 minute)

Log in as `karthik@campus.edu`.

1. Book **Digital Multimeter**, quantity **5**, tomorrow **15:00–17:00**.
   It is refused: *"Only 2 of 20 unit(s) of Digital Multimeter are free…"*.
2. Say: "18 are already requested at that time. The sweep-line algorithm finds
   the peak usage."
3. Change the quantity to **2** and click **Request booking** again. This time
   it is accepted.

## Scene 4: Problem report (30 seconds)

Still as Karthik, use **Report a problem**:

1. Choose **Digital Oscilloscope**, set **Critical**, and type "Screen is blank".
2. Click **Send report**.

The table now shows the oscilloscope as **DAMAGED**. Point out that it has gone
from the Book list.

## Scene 5: Faculty approvals (1 minute)

Log out, then log in as `meena@campus.edu` and open **Bookings**.

1. Under **Waiting for approval**, click **Approve** on Asha's request.
2. Click **Reject** on Karthik's request and type a reason (e.g. "Please book a
   smaller quantity").

Say: "The student sees the reason. If a student edits the page to show these
buttons, the server still refuses with a 403 error."

## Scene 6: Technician (1 minute)

Log out, then log in as `suresh@campus.edu` and open **Maintenance**.

1. Show that the queue is sorted most urgent first. Say: "It's a
   `std::priority_queue`; `Ticket::operator<` decides the order."
2. Click **Take next ticket**. It takes the critical oscilloscope ticket.
3. Click **Resolve**, type "Replaced the display cable", and click **OK**
   (repaired).
4. Open **Equipment & labs**. The oscilloscope is **AVAILABLE** again.

## Scene 7: Admin (45 seconds)

Log out, then log in as `admin@campus.edu` and open **Admin**.

1. Click **All bookings (CSV)** and **Summary report (text)**. Say: "Each report
   is also saved on the server with `ofstream`."
2. Add a user, for example a technician.

## Scene 8: Code and tests (45 seconds)

In VS Code, show:

- `User.hpp` (the class hierarchy)
- `Repository.hpp` (the template)
- `BookingService::peakUsage`

Then run `ctest --preset dev` to show the 41 passing tests.

**Closing line:** "Every rule is in C++ classes, tested, and checked on the server."
