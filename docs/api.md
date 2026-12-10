# REST API Reference

Base URL: `http://localhost:8080` (or `CRM_PORT`). All request and response
bodies are JSON. Requests with a body **must** send
`Content-Type: application/json`, or they get 400. This also blocks
cross-site form posts (CSRF).

Status: **Phase 6**. All 46 endpoints below are implemented and tested
(`backend/tests/test_api_*.cpp`, `test_reports.cpp`, `test_report_exports.cpp`), and every endpoint × role pair is checked by `test_authorization_matrix.cpp` (see [testing.md](testing.md)).

Every data-changing request (POST/PUT/DELETE except logout) must send a
JSON body, even if it is just `{}`.

## Conventions

**Authentication.** `POST /api/auth/login` sets an `HttpOnly; SameSite=Strict`
cookie named `crm_session`. Browsers send it automatically. JavaScript
cannot read it.

**Errors** always look like this:

```json
{ "error": { "code": "FORBIDDEN", "message": "STUDENT accounts do not have the MANAGE_USERS permission" } }
```

| Status | code | When |
|---|---|---|
| 400 | `VALIDATION_ERROR` | missing/invalid field, not JSON, weak password |
| 401 | `INVALID_USER` | wrong email/password, not logged in, session expired |
| 403 | `FORBIDDEN` | logged in, but your role may not do this; account deactivated |
| 404 | `NOT_FOUND` | record or endpoint doesn't exist |
| 409 | `CONSTRAINT_VIOLATION` | duplicate email or other conflicting data |
| 409 | `BOOKING_CONFLICT` | the resource is already reserved for (part of) that time |
| 409 | `EQUIPMENT_UNAVAILABLE` | damaged / under maintenance / retired equipment, inactive lab |
| 409 | `INVALID_STATE_TRANSITION` | e.g. approving a rejected booking, cancelling one that has started |
| 429 | `TOO_MANY_REQUESTS` | 5 failed logins within 15 min: that email is locked for 15 min |
| 500 | `INTERNAL_ERROR` | unexpected server error (details only in the server log) |

## System

### `GET /api/health`
No login. `200 {"status":"ok","version":"0.1.0","sqliteVersion":"3.49.1","cppStandard":201703,"database":{"schemaVersion":1,"users":9,"labs":5,"equipment":15}}`

## Authentication

### `POST /api/auth/register`
Student self-registration. Staff accounts are created by an admin. On
success the new student is logged in (session cookie set).

```json
{ "fullName": "Nila Das", "email": "nila@campus.edu", "password": "Robotics2026",
  "department": "IT", "rollNumber": "23IT050", "yearOfStudy": 2 }
```
`201` → profile (see `/api/auth/me`) + `expiresAt`. `409` if the email or roll number is taken.

Password rules: 8–128 characters, at least one letter and one digit.

### `POST /api/auth/login`
`{"email": "...", "password": "..."}` → `200` profile + `expiresAt` + `Set-Cookie`.
A wrong password and an unknown email give the same `401`.

### `POST /api/auth/logout`
Ends the session and clears the cookie. `200 {"message":"Logged out"}`.

### `GET /api/auth/me`
The logged-in user's profile. `dashboardWidgets` and `permissions` come from
the role's virtual functions:

```json
{
  "user": { "id": 6, "fullName": "Asha Raman", "email": "asha.raman@campus.edu", "role": "STUDENT",
            "department": "IT", "active": true, "rollNumber": "23IT001", "yearOfStudy": 2 },
  "permissions": ["VIEW_LABS", "VIEW_EQUIPMENT", "CREATE_EQUIPMENT_BOOKING", "CANCEL_OWN_BOOKING", "REPORT_DAMAGE"],
  "dashboardWidgets": ["available-equipment", "my-bookings", "my-damage-reports", "notifications"],
  "maxActiveBookings": 3
}
```

### `PUT /api/auth/password`
`{"currentPassword": "...", "newPassword": "..."}` → `200`. **All** sessions
of the user end, including this one, so the user must log in again.

## User management (admin only: `MANAGE_USERS`)

### `GET /api/users[?role=STUDENT|FACULTY|TECHNICIAN|ADMIN]`
`200 {"users": [ user, ... ]}`. Never includes password hashes.

### `POST /api/users`
```json
{ "role": "FACULTY", "fullName": "Dr. Kavya Nair", "email": "kavya.nair@campus.edu",
  "password": "Teaching2026", "department": "ECE", "designation": "Associate Professor" }
```
Students also need `rollNumber` and `yearOfStudy`; technicians may have
`specialization`. `201 {"user": {...}}`.

### `PUT /api/users/{id}/status`
`{"active": false}` deactivates the account and logs it out everywhere.
Admins can't deactivate themselves. `200 {"user": {...}}`.

## Equipment (`VIEW_EQUIPMENT`; changes need `MANAGE_EQUIPMENT`)

| Method & path | Body | Result |
|---|---|---|
| `GET /api/equipment?q=kit&category=IoT&labId=4` | – | `{"equipment":[...]}`. `q` matches name or asset tag, all filters optional; an unknown `labId` is 404 |
| `GET /api/equipment/{id}` | – | `{"equipment":{...}}` |
| `POST /api/equipment` | `{"assetTag","name","category","labId"?,"quantityTotal","conditionNote"?}` | 201 |
| `PUT /api/equipment/{id}` | same as POST | 200 (the status is not changed by edits) |
| `PUT /api/equipment/{id}/status` | `{"status":"RETIRED"}` | 200, or 409 if that change isn't allowed |
| `DELETE /api/equipment/{id}` | – | 200, or 409 "…Retire it instead" if it has history |

An equipment object:

```json
{ "id": 4, "assetTag": "ARD-001", "name": "Arduino Uno Kit", "category": "Microcontrollers",
  "labId": 4, "labName": "IOT-301 IoT & Embedded Lab", "quantityTotal": 25,
  "status": "AVAILABLE", "effectiveStatus": "AVAILABLE", "availableNow": 22,
  "bookable": true, "conditionNote": "" }
```
`status` is the stored physical state. `effectiveStatus` becomes `BOOKED` when
every unit is in use right now.

## Labs (`VIEW_LABS`; changes need `MANAGE_LABS`)

| Method & path | Body | Result |
|---|---|---|
| `GET /api/labs[?includeInactive=1]` | – | `{"labs":[...]}`. Inactive labs are for admins only |
| `GET /api/labs/{id}` | – | `{"lab":{...}}` |
| `GET /api/labs/{id}/schedule?from=2026-11-20&days=7` | – | `{"from","bookings":[...]}`: pending, approved and completed bookings (max 31 days) |
| `POST /api/labs` | `{"code","name","building"?,"capacity","openTime"?,"closeTime"?,"active"?}` | 201 |
| `PUT /api/labs/{id}` | same | 200 |
| `DELETE /api/labs/{id}` | – | 409 if equipment/bookings still refer to it |

## Bookings

| Method & path | Who | Body / notes |
|---|---|---|
| `GET /api/bookings?scope=mine` | everyone | your bookings, newest first |
| `GET /api/bookings?scope=pending` | `APPROVE_BOOKINGS` | requests waiting for approval (not your own) |
| `GET /api/bookings?scope=all&status=APPROVED` | `VIEW_ALL_BOOKINGS` | every booking |
| `GET /api/bookings/{id}` | owner, approvers, admins | |
| `POST /api/bookings` | students: equipment; staff: equipment + labs | `{"resourceType":"EQUIPMENT","resourceId":4,"quantity":2,"start":"2026-12-15T10:00","end":"2026-12-15T12:00","purpose":"..."}` |
| `PUT /api/bookings/{id}/approve` | `APPROVE_BOOKINGS`, not your own | `{"note"?}`. Availability is re-checked |
| `PUT /api/bookings/{id}/reject` | `APPROVE_BOOKINGS`, not your own | `{"reason"}` (required) |
| `PUT /api/bookings/{id}/cancel` | owner, or admin for others | `{}`. Approved bookings only before they start |

Rules: a booking must start in the future, at most 90 days ahead. Equipment
can be booked for at most 3 days, and labs within one day's opening hours.
Student requests start `PENDING`, while staff bookings are approved
automatically. Each role has a limit on active bookings (student 3, faculty
10, admin 20). Conflicts return `409 BOOKING_CONFLICT`, and damaged or
retired equipment returns `409 EQUIPMENT_UNAVAILABLE`. Approved bookings
become `COMPLETED` once they end.

## Maintenance

| Method & path | Who | Body / notes |
|---|---|---|
| `GET /api/maintenance?scope=mine` | everyone | tickets you reported |
| `GET /api/maintenance?scope=queue` | `VIEW_MAINTENANCE` | open tickets, most urgent first |
| `GET /api/maintenance?scope=worklist` | technicians | your tickets: in progress first, then assigned |
| `GET /api/maintenance?scope=all&equipmentId=1` | `VIEW_MAINTENANCE` | history |
| `GET /api/maintenance/next` | technicians | most urgent unassigned ticket, or `null` |
| `GET /api/maintenance/{id}` | reporter or `VIEW_MAINTENANCE` | |
| `POST /api/maintenance` | `REPORT_DAMAGE` | `{"equipmentId","priority":"LOW\|MEDIUM\|HIGH\|CRITICAL","description"}`. HIGH/CRITICAL mark the item DAMAGED |
| `PUT /api/maintenance/{id}/accept` | technicians | `{}`. Equipment goes to UNDER_MAINTENANCE |
| `PUT /api/maintenance/{id}/assign` | admins | `{"technicianId"}` |
| `PUT /api/maintenance/{id}/start` | assigned technician / admin | `{}` |
| `PUT /api/maintenance/{id}/resolve` | assigned technician / admin | `{"note","repaired":true}`. Repaired → item AVAILABLE, otherwise RETIRED |
| `PUT /api/maintenance/{id}/escalate` | `MANAGE_MAINTENANCE` | `{}`. Raises the priority one level |

## Notifications (your own only)

| Method & path | Body | Result |
|---|---|---|
| `GET /api/notifications[?unread=1]` | – | `{"notifications":[...],"unreadCount":2}` (newest first, max 50) |
| `PUT /api/notifications/{id}/read` | `{}` | 404 if it isn't yours |
| `PUT /api/notifications/read-all` | `{}` | |

Notifications are sent when a booking is submitted, approved, rejected or
cancelled, when a ticket is reported (to all technicians), and when a ticket
is accepted, assigned, started or resolved (to the reporter).

## Analytics and audit (admins)

| Method & path | Permission | Result |
|---|---|---|
| `GET /api/reports/summary` | `VIEW_ANALYTICS` | `{labs:{total,active}, equipment:{items,units,byStatus}, bookings:{byStatus}, maintenance:{byStatus,openByPriority}, users:{byRole}}`. Equipment counts use the live status (incl. `BOOKED`) |
| `GET /api/reports/lab-utilization?days=30` | `VIEW_ANALYTICS` | `{from, days, labs:[{labId,code,name,bookedMinutes,availableMinutes,percent}]}`. The share of each active lab's opening hours used by approved/completed bookings, highest first |
| `GET /api/audit?limit=20` | `VIEW_AUDIT_LOG` | `{entries:[{id,userName,action,entityType,entityId,details,createdAt}]}`, newest first (max 200) |

### Reports (`VIEW_ANALYTICS`)

Periods use `?from=YYYY-MM-DD&to=YYYY-MM-DD` (whole days, inclusive, at most
366 days). The default is the last 30 days including today.

| Method & path | Result |
|---|---|
| `GET /api/reports/usage` | `{from, to, labs:[utilization rows], equipment:[{id,assetTag,name,category,labName,bookings,unitHours}], bookingsByStatus, bookingsPerDay:[{date,count}]}`. Equipment is sorted by unit-hours (units × hours reserved by approved/completed bookings inside the period). Every day of the period is listed, and rejected/cancelled requests don't count as demand |
| `GET /api/reports/maintenance` | `{from, to, reported, closed, averageResolutionHours, byPriority, byStatus, averageHoursByPriority, technicians:[{id,name,closedInPeriod,openNow}], mostReportedEquipment:[{name,tickets}]}` |
| `GET /api/reports/inventory` | `{items:[{id,assetTag,name,category,labCode,quantityTotal,unitsInUse,availableNow,effectiveStatus,openTickets}], categories:[{category,items,units,availableNow,outOfService}]}` |

### Exports (`EXPORT_REPORTS`; the audit log also needs `VIEW_AUDIT_LOG`)

`GET /api/reports/{usage|maintenance|inventory|audit}/export?format=csv|txt&from=&to=`

The response is the file itself (`Content-Disposition: attachment`):
- **csv**: `text/csv`, RFC 4180 (CRLF line endings), formula cells neutralised.
- **txt**: `text/plain`, a printable report with aligned columns.

A copy is saved on the server in `data/reports/` (next to `CRM_LOG_DIR`), and a
`REPORT_EXPORTED` entry is written to the audit log.

Pending requests that were not approved before their start time are
cancelled automatically, with the note "Expired: …", and the requester is
notified. This runs whenever bookings are listed.

## Trying it with curl

```bash
curl -i -c cookies.txt -H "Content-Type: application/json" \
     -d '{"email":"admin@campus.edu","password":"Campus2026"}' http://localhost:8080/api/auth/login
curl -b cookies.txt http://localhost:8080/api/auth/me
curl -b cookies.txt http://localhost:8080/api/users?role=TECHNICIAN
```
