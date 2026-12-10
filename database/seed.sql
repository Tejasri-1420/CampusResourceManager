-- database/seed.sql
-- Sample data for development and demonstrations. Loaded only when the
-- database is created AND CRM_SEED_DEMO=1 is set. To start again, stop the
-- server and delete data/campus.db.
--
-- Passwords: every account has password_hash '!' which means "login
-- disabled". Phase 4 (authentication with libsodium) adds a step that sets
-- real, hashed demo passwords. Plain-text passwords are never stored here.
--
-- Explicit ids are used so the foreign keys below are easy to follow.

-- ------------------------------------------------------------------ users
INSERT INTO users (id, full_name, email, password_hash, role, department,
                   roll_number, year_of_study, designation, specialization) VALUES
    (1, 'Lakshmi Narayanan', 'admin@campus.edu',          '!', 'ADMIN',      'Administration', NULL,      NULL, NULL,                  NULL),
    (2, 'Dr. Meena Iyer',    'meena.iyer@campus.edu',     '!', 'FACULTY',    'IT',             NULL,      NULL, 'Professor',           NULL),
    (3, 'Dr. Arjun Rao',     'arjun.rao@campus.edu',      '!', 'FACULTY',    'CSE',            NULL,      NULL, 'Assistant Professor', NULL),
    (4, 'Suresh Babu',       'suresh.babu@campus.edu',    '!', 'TECHNICIAN', 'Lab Services',   NULL,      NULL, NULL,                  'Electronics'),
    (5, 'Priya Sharma',      'priya.sharma@campus.edu',   '!', 'TECHNICIAN', 'Lab Services',   NULL,      NULL, NULL,                  'Networking'),
    (6, 'Asha Raman',        'asha.raman@campus.edu',     '!', 'STUDENT',    'IT',             '23IT001', 2,    NULL,                  NULL),
    (7, 'Karthik S',         'karthik.s@campus.edu',      '!', 'STUDENT',    'IT',             '23IT014', 2,    NULL,                  NULL),
    (8, 'Divya Menon',       'divya.menon@campus.edu',    '!', 'STUDENT',    'CSE',            '22CS031', 3,    NULL,                  NULL),
    (9, 'Rahul Verma',       'rahul.verma@campus.edu',    '!', 'STUDENT',    'ECE',            '24EC007', 1,    NULL,                  NULL);

-- ------------------------------------------------------------------- labs
INSERT INTO labs (id, code, name, building, capacity, open_time, close_time) VALUES
    (1, 'CSL-101', 'Programming Lab',      'Block A', 60, '08:00', '18:00'),
    (2, 'CSL-102', 'Networks Lab',         'Block A', 40, '08:00', '18:00'),
    (3, 'ECL-201', 'Electronics Lab',      'Block B', 36, '09:00', '17:00'),
    (4, 'IOT-301', 'IoT & Embedded Lab',   'Block C', 30, '08:00', '18:00'),
    (5, 'PRJ-401', 'Project Lab',          'Block C', 24, '08:00', '20:00');

-- -------------------------------------------------------------- equipment
INSERT INTO equipment (id, asset_tag, name, category, lab_id, quantity_total, status, condition_note) VALUES
    ( 1, 'OSC-001', 'Digital Oscilloscope',     'Electronics',      3,  6, 'AVAILABLE',         ''),
    ( 2, 'FG-001',  'Function Generator',       'Electronics',      3,  8, 'AVAILABLE',         ''),
    ( 3, 'MM-001',  'Digital Multimeter',       'Electronics',      3, 20, 'AVAILABLE',         ''),
    ( 4, 'ARD-001', 'Arduino Uno Kit',          'Microcontrollers', 4, 25, 'AVAILABLE',         ''),
    ( 5, 'RPI-001', 'Raspberry Pi 4 Kit',       'Microcontrollers', 4, 12, 'AVAILABLE',         ''),
    ( 6, 'SNS-001', 'IoT Sensor Pack',          'IoT',              4, 15, 'AVAILABLE',         ''),
    ( 7, 'RTR-001', 'Cisco Router 2901',        'Networking',       2,  6, 'AVAILABLE',         'Console port intermittent'),
    ( 8, 'SW-001',  'Managed Switch 24-port',   'Networking',       2,  8, 'AVAILABLE',         ''),
    ( 9, 'CBL-001', 'Crimping Tool Kit',        'Networking',       2, 10, 'AVAILABLE',         ''),
    (10, 'PRJ-001', 'Epson Projector',          'AV',               5,  3, 'AVAILABLE',         ''),
    (11, 'CAM-001', 'DSLR Camera',              'AV',               5,  2, 'UNDER_MAINTENANCE', 'Autofocus fault'),
    (12, '3DP-001', '3D Printer',               'Fabrication',      5,  1, 'DAMAGED',           'Nozzle jammed'),
    (13, 'PC-001',  'Workstation PC',           'Computers',        1, 60, 'AVAILABLE',         ''),
    (14, 'VR-001',  'VR Headset',               'AV',            NULL,  4, 'AVAILABLE',         'Kept in store room'),
    (15, 'LAP-OLD', 'Old Laptop',               'Computers',        1,  5, 'RETIRED',           'Replaced in 2025');

-- --------------------------------------------------------------- bookings
INSERT INTO bookings (id, user_id, resource_type, lab_id, equipment_id, quantity,
                      start_time, end_time, purpose, status, decided_by, decision_note, created_at) VALUES
    (1, 6, 'EQUIPMENT', NULL,  4, 3, '2026-11-20 10:00', '2026-11-20 12:00', 'Line-follower robot', 'APPROVED',  2, '',                              '2026-11-15 09:10'),
    (2, 7, 'EQUIPMENT', NULL,  1, 2, '2026-11-21 14:00', '2026-11-21 16:00', 'Signals assignment',  'PENDING',   NULL, '',                            '2026-11-17 11:30'),
    (3, 2, 'LAB',          2, NULL, 1, '2026-11-20 09:00', '2026-11-20 11:00', 'CN practical batch A', 'APPROVED', 1, '',                              '2026-11-14 16:00'),
    (4, 3, 'LAB',          1, NULL, 1, '2026-11-24 13:00', '2026-11-24 16:00', 'OOP lab test',        'PENDING',   NULL, '',                            '2026-11-18 08:45'),
    (5, 8, 'EQUIPMENT', NULL,  5, 1, '2026-11-17 10:00', '2026-11-17 12:00', 'Home automation demo', 'COMPLETED', 3, '',                              '2026-11-12 10:00'),
    (6, 9, 'EQUIPMENT', NULL, 10, 1, '2026-11-19 15:00', '2026-11-19 16:00', 'Club presentation',   'REJECTED',  2, 'Projector reserved for seminar', '2026-11-16 13:20'),
    (7, 6, 'EQUIPMENT', NULL,  3, 4, '2026-11-22 10:00', '2026-11-22 13:00', 'Circuit testing',     'CANCELLED', NULL, '',                            '2026-11-16 15:00'),
    (8, 8, 'EQUIPMENT', NULL,  6, 2, '2026-11-23 09:00', '2026-11-23 11:00', 'Weather station',     'PENDING',   NULL, '',                            '2026-11-18 07:55');

-- ------------------------------------------------------------ maintenance
INSERT INTO maintenance (id, equipment_id, reported_by, technician_id, priority, status,
                         description, resolution_note, reported_at, resolved_at) VALUES
    (1, 11, 7, 4,    'HIGH',     'IN_PROGRESS', 'Autofocus motor not responding',       '',                     '2026-11-16 10:15', NULL),
    (2, 12, 3, NULL, 'CRITICAL', 'OPEN',        'Nozzle jammed, bed heater error E3',   '',                     '2026-11-17 14:40', NULL),
    (3,  1, 6, 4,    'LOW',      'RESOLVED',    'Probe cable loose on unit 4',          'Replaced probe cable', '2026-11-10 09:00', '2026-11-11 12:30'),
    (4,  7, 2, 5,    'MEDIUM',   'ASSIGNED',    'Console port drops connection',        '',                     '2026-11-18 09:20', NULL);

-- ---------------------------------------------------------- notifications
INSERT INTO notifications (user_id, type, message, is_read, created_at) VALUES
    (6, 'BOOKING_APPROVED',   'Your booking #1 (Arduino Uno Kit x3, 20 Nov 10:00) was approved.', 0, '2026-11-15 12:00'),
    (9, 'BOOKING_REJECTED',   'Your booking #6 was rejected: Projector reserved for seminar.',   0, '2026-11-16 14:00'),
    (8, 'BOOKING_APPROVED',   'Your booking #5 (Raspberry Pi 4 Kit) was approved.',              1, '2026-11-12 11:00'),
    (7, 'MAINTENANCE_UPDATE', 'Ticket #1 (DSLR Camera) is now IN_PROGRESS.',                     0, '2026-11-17 09:00'),
    (4, 'MAINTENANCE_UPDATE', 'Ticket #1 (DSLR Camera) was assigned to you.',                    1, '2026-11-16 11:00'),
    (5, 'MAINTENANCE_UPDATE', 'Ticket #4 (Cisco Router 2901) was assigned to you.',              0, '2026-11-18 09:30');

-- ------------------------------------------------------------- audit_logs
INSERT INTO audit_logs (user_id, action, entity_type, entity_id, details, created_at) VALUES
    (NULL, 'DATABASE_SEEDED',      '',            NULL, 'Demo data loaded',               '2026-11-10 08:00'),
    (1,    'BOOKING_APPROVED',     'BOOKING',     3,    'CN practical batch A',           '2026-11-14 16:30'),
    (2,    'BOOKING_APPROVED',     'BOOKING',     1,    '',                               '2026-11-15 12:00'),
    (2,    'BOOKING_REJECTED',     'BOOKING',     6,    'Projector reserved for seminar', '2026-11-16 14:00'),
    (4,    'MAINTENANCE_ASSIGNED', 'MAINTENANCE', 1,    'Accepted by technician',         '2026-11-16 11:00'),
    (4,    'MAINTENANCE_RESOLVED', 'MAINTENANCE', 3,    'Replaced probe cable',           '2026-11-11 12:30');
