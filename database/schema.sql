-- LabOps database: 4 tables and 2 views.
-- "IF NOT EXISTS" lets the program run this file every time it starts.

CREATE TABLE IF NOT EXISTS users (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    name          TEXT NOT NULL,
    email         TEXT NOT NULL UNIQUE,
    role          TEXT NOT NULL CHECK (role IN ('STUDENT','FACULTY','TECHNICIAN','ADMIN')),
    password_hash TEXT NOT NULL
);

-- Equipment and labs share one table; "kind" says which one a row is.
CREATE TABLE IF NOT EXISTS resources (
    id       INTEGER PRIMARY KEY AUTOINCREMENT,
    kind     TEXT NOT NULL CHECK (kind IN ('EQUIPMENT','LAB')),
    code     TEXT NOT NULL UNIQUE,
    name     TEXT NOT NULL,
    location TEXT NOT NULL DEFAULT '',
    category TEXT NOT NULL DEFAULT '',          -- equipment only
    units    INTEGER NOT NULL CHECK (units > 0), -- how many exist (a lab is 1 room)
    seats    INTEGER NOT NULL DEFAULT 0,         -- labs only
    status   TEXT NOT NULL DEFAULT 'AVAILABLE' CHECK (status IN ('AVAILABLE','DAMAGED','RETIRED'))
);

CREATE TABLE IF NOT EXISTS bookings (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id     INTEGER NOT NULL REFERENCES users(id),
    resource_id INTEGER NOT NULL REFERENCES resources(id),
    quantity    INTEGER NOT NULL CHECK (quantity > 0),
    start_time  TEXT NOT NULL,                   -- "YYYY-MM-DD HH:MM"
    end_time    TEXT NOT NULL,
    purpose     TEXT NOT NULL DEFAULT '',
    status      TEXT NOT NULL CHECK (status IN ('PENDING','APPROVED','REJECTED','CANCELLED')),
    note        TEXT NOT NULL DEFAULT '',        -- reason for a rejection
    CHECK (end_time > start_time)
);

CREATE TABLE IF NOT EXISTS tickets (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    resource_id   INTEGER NOT NULL REFERENCES resources(id),
    reported_by   INTEGER NOT NULL REFERENCES users(id),
    technician_id INTEGER REFERENCES users(id),  -- NULL until someone accepts it
    priority      INTEGER NOT NULL CHECK (priority BETWEEN 1 AND 4), -- 1 Low .. 4 Critical
    status        TEXT NOT NULL CHECK (status IN ('OPEN','IN_PROGRESS','RESOLVED')),
    problem       TEXT NOT NULL,
    resolution    TEXT NOT NULL DEFAULT '',
    reported_at   TEXT NOT NULL
);

-- Views add the names we show on screen, so the C++ code needs no JOINs.
CREATE VIEW IF NOT EXISTS booking_view AS
    SELECT b.*, u.name AS user_name, r.name AS resource_name, r.kind AS resource_kind
    FROM bookings b JOIN users u ON u.id = b.user_id JOIN resources r ON r.id = b.resource_id;

CREATE VIEW IF NOT EXISTS ticket_view AS
    SELECT t.*, r.name AS resource_name, u.name AS reporter_name,
           IFNULL(tech.name, '') AS technician_name
    FROM tickets t JOIN resources r ON r.id = t.resource_id
    JOIN users u ON u.id = t.reported_by
    LEFT JOIN users tech ON tech.id = t.technician_id;
