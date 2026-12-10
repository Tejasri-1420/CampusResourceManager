# REST API Reference

Base URL: `http://localhost:8080` (or `CRM_PORT`). All request and response
bodies are JSON. Requests with a body **must** send
`Content-Type: application/json`, or they get 400. This also blocks
cross-site form posts (CSRF).

Status: **Phase 4a**. The authentication and user-management endpoints
below are implemented and tested (`backend/tests/test_api_auth.cpp`).
Equipment, lab, booking, maintenance, notification and report endpoints
arrive in Phase 4b.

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
| 409 | `BOOKING_CONFLICT`, `EQUIPMENT_UNAVAILABLE`, `INVALID_STATE_TRANSITION` | (Phase 4b) |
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

## Trying it with curl

```bash
curl -i -c cookies.txt -H "Content-Type: application/json" \
     -d '{"email":"admin@campus.edu","password":"Campus2026"}' http://localhost:8080/api/auth/login
curl -b cookies.txt http://localhost:8080/api/auth/me
curl -b cookies.txt http://localhost:8080/api/users?role=TECHNICIAN
```
