# Class Design (UML)

Status: **design** (Phase 1). Classes are implemented in Phases 2–4; this file
is updated whenever the real code differs from the plan.

All code lives in namespace `crm` with sub-namespaces:
`crm::models`, `crm::services`, `crm::repositories`, `crm::database`,
`crm::exceptions`, `crm::util`, `crm::core`, `crm::routes`.

## 1. User hierarchy (Unit III)

```mermaid
classDiagram
    direction TB
    class User {
        <<abstract>>
        #long long id_
        #string fullName_
        #string email_
        #string department_
        #bool active_
        -static atomic~int~ liveObjects_
        +User(id, name, email, dept, active)
        +virtual ~User()
        +role()* Role
        +permissions()* set~Permission~
        +dashboardWidgets()* vector~string~
        +maxActiveBookings() int
        +can(Permission p) bool
        +require(Permission p)
        +roleName() string
        #printDetails(ostream&)
        +id() long long
        +email() string
        +static liveObjects() int
        +friend operator<<(ostream&, const User&)
    }
    class Student {
        -string rollNumber_
        -int yearOfStudy_
        +role() Role
        +permissions() set~Permission~
        +dashboardWidgets() vector~string~
        +maxActiveBookings() int
    }
    class Faculty {
        -string designation_
        +role() Role
        +permissions() set~Permission~
        +dashboardWidgets() vector~string~
    }
    class Technician {
        -string specialization_
        +role() Role
        +permissions() set~Permission~
        +dashboardWidgets() vector~string~
    }
    class Admin {
        +role() Role
        +permissions() set~Permission~
        +dashboardWidgets() vector~string~
    }
    class UserData {
        <<struct>>
        +id, role, fullName, email, department, active
        +rollNumber, yearOfStudy, designation, specialization
    }
    User <|-- Student
    User <|-- Faculty
    User <|-- Technician
    User <|-- Admin
    UserData ..> User : createUser() / toUserData()
```

`can()` is a non-virtual function that calls the virtual `permissions()` —
runtime polymorphism decides which role's rules apply.

**Implemented (Phase 2a):** `models/User.hpp`, `Student.hpp`, `Faculty.hpp`,
`Technician.hpp`, `Admin.hpp`, `UserFactory.hpp`. Changes from the first
plan: (1) `User` holds **no password hash**, so a User object can never leak
it into logs or JSON; (2) the factory is two free functions
(`createUser`, `toUserData`) rather than a class with only static members.

## 2. Entities and value types (Units I, II)

```mermaid
classDiagram
    class DateTime {
        -long long minutesSinceEpoch_
        +static parse(string) DateTime
        +toString() string
        +operator<(DateTime) bool
        +operator==(DateTime) bool
        +operator+(int minutes) DateTime
        +operator-(DateTime) int
        +friend operator<<(ostream&, DateTime)
        +friend operator>>(istream&, DateTime&)
    }
    class TimeSlot {
        -DateTime start_
        -DateTime end_
        +overlaps(TimeSlot) bool
        +durationMinutes() int
        +contains(DateTime) bool
        +friend intersect(TimeSlot, TimeSlot) optional~TimeSlot~
    }
    class Equipment {
        -long long id_
        -string assetTag_
        -string name_
        -string category_
        -long long labId_
        -int quantityTotal_
        -EquipmentStatus status_
        -string condition_
        +isBookable() bool
        +changeStatus(EquipmentStatus)
        +operator!() bool
        +operator+=(int) Equipment&
        +operator-=(int) Equipment&
        +operator==(Equipment) bool
        +friend operator<<(ostream&, Equipment)
        +friend operator>>(istream&, Equipment&)
    }
    class Lab {
        -long long id_
        -string code_
        -string name_
        -string building_
        -int capacity_
        -bool active_
    }
    class Booking {
        -long long id_
        -long long userId_
        -ResourceType resourceType_
        -long long resourceId_
        -int quantity_
        -TimeSlot slot_
        -BookingStatus status_
        +canTransitionTo(BookingStatus) bool
        +approve() / reject() / cancel() / complete()
        +overlapsWith(Booking) bool
    }
    class MaintenanceRequest {
        -long long id_
        -long long equipmentId_
        -long long reportedBy_
        -optional~long long~ technicianId_
        -Priority priority_
        -MaintenanceStatus status_
        -DateTime reportedAt_
        +operator++() MaintenanceRequest&
        +operator<(MaintenanceRequest) bool
    }
    class Notification {
        -long long id_
        -long long userId_
        -NotificationType type_
        -string message_
        -bool read_
    }
    class AuditLog {
        -long long id_
        -optional~long long~ userId_
        -string action_
        -string entity_
        -string details_
        -DateTime at_
    }
    TimeSlot *-- "2" DateTime
    Booking *-- TimeSlot
    Lab "1" o-- "*" Equipment : houses
    Booking ..> Lab : reserves
    Booking ..> Equipment : reserves
    MaintenanceRequest ..> Equipment : about
```

**Implemented (Phase 2b).** All seven entity classes and `User` derive from
`PersistentEntity`, which holds the database id (`id()`, `isPersisted()`,
`assignId()`) and has a protected constructor and destructor:

```mermaid
classDiagram
    class PersistentEntity {
        -long long id_
        +id() long long
        +isPersisted() bool
        +assignId(long long)
        #PersistentEntity(id)
        #~PersistentEntity()
    }
    PersistentEntity <|-- User
    PersistentEntity <|-- Equipment
    PersistentEntity <|-- Lab
    PersistentEntity <|-- Booking
    PersistentEntity <|-- MaintenanceRequest
    PersistentEntity <|-- Notification
    PersistentEntity <|-- AuditLog
```

Conflict detection lives in `services/ConflictDetection.hpp` as two free
functions, `peakReservedUnits()` and `ensureNoConflict()`, which use a
sweep-line algorithm. `MaintenanceQueue` and its `LessUrgent` comparator live
in `services/MaintenanceQueue.hpp`.

We decided **not** to overload `&&` for "overlaps": an overloaded `&&` loses
short-circuit evaluation, which surprises readers. `overlaps()` is clearer.

Enums (`enum class`, user-defined types): `Role`, `Permission`,
`EquipmentStatus`, `BookingStatus`, `ResourceType`, `Priority`,
`MaintenanceStatus`, `NotificationType`.

### State machines enforced in C++

```mermaid
stateDiagram-v2
    direction LR
    state "Booking" as B {
        [*] --> Pending
        Pending --> Approved
        Pending --> Rejected
        Pending --> Cancelled
        Approved --> Cancelled : before start
        Approved --> Completed : after end
    }
```

```mermaid
stateDiagram-v2
    direction LR
    state "Equipment" as E {
        [*] --> Available
        Available --> Damaged : reported
        Available --> UnderMaintenance
        Damaged --> UnderMaintenance : technician accepts
        UnderMaintenance --> Available : repaired
        UnderMaintenance --> Retired : beyond repair
        Available --> Retired
        Damaged --> Retired
    }
```

## 3. Templates, repositories and database (Units IV, V)

```mermaid
classDiagram
    class Database {
        -sqlite3* handle_
        +Database(path)
        +~Database()
        +prepare(sql) Statement
        +execute(sql)
        +lastInsertId() long long
    }
    class Statement {
        -sqlite3_stmt* stmt_
        +bind(int, T) Statement&
        +step() bool
        +columnText(int) string
        +~Statement()
    }
    class Transaction {
        -Database& db_
        -bool committed_
        +commit()
        +~Transaction() rollback if not committed
    }
    class Repository~Entity, Key=long long~ {
        <<abstract template>>
        #Database& db_
        -static size_t queriesExecuted_
        +findById(Key)* optional~Entity~
        +findAll()* vector~Entity~
        +insert(Entity)* Key
        +update(Entity)* bool
        +remove(Key)* bool
    }
    class AppendOnlyRepository~Entity~ {
        <<template>>
        +append(Entity) Key
        +findAll() vector~Entity~
    }
    class UserRepository
    class EquipmentRepository {
        +search(SearchQuery) vector~Equipment~
        +findByLab(long long) vector~Equipment~
    }
    class LabRepository
    class BookingRepository {
        +findOverlapping(resource, TimeSlot) vector~Booking~
    }
    class MaintenanceRepository
    class AuditLogRepository
    class Page~T, size_t PageSize=20~ {
        <<template>>
        +items vector~T~
        +pageNumber
        +totalItems
    }
    Database *-- Statement : creates
    Transaction --> Database
    Repository <|-- UserRepository
    Repository <|-- EquipmentRepository
    Repository <|-- LabRepository
    Repository <|-- BookingRepository
    Repository <|-- MaintenanceRepository
    Repository <|.. AppendOnlyRepository : protected inheritance
    AppendOnlyRepository <|-- AuditLogRepository
    Repository --> Database
```

## 4. Services and exceptions

```mermaid
classDiagram
    class AuthenticationService {
        +registerStudent(...) unique_ptr~User~
        +login(email, password) Session
        +logout(token)
        +userFromToken(token) unique_ptr~User~
    }
    class InventoryService {
        +search(long long id) optional~Equipment~
        +search(string name) vector~Equipment~
        +search(string text, string category) vector~Equipment~
        +add / update / retire
    }
    class LabService
    class BookingService {
        +create(User&, BookingRequest) Booking
        +approve(User&, id) Booking
        +reject(User&, id, reason) Booking
        +cancel(User&, id) Booking
    }
    class MaintenanceService {
        -list~MaintenanceRequest~ openTickets_
        -MaintenanceQueue queue_
        +report(User&, ...) MaintenanceRequest
        +nextTicket() MaintenanceRequest
        +assign / updateStatus
    }
    class MaintenanceQueue {
        <<private inheritance from priority_queue>>
        +push / top / pop / size
    }
    class NotificationService
    class ReportService {
        +usage() / maintenance() / inventory()
        +exportCsv(path)
    }
    class AppException {
        <<runtime_error>>
        +httpStatus() int
    }
    class BookingConflictException
    class EquipmentUnavailableException
    class UnauthorizedAccessException
    class InvalidUserException
    class ValidationException
    class NotFoundException
    class DatabaseException
    AppException <|-- BookingConflictException
    AppException <|-- EquipmentUnavailableException
    AppException <|-- UnauthorizedAccessException
    AppException <|-- InvalidUserException
    AppException <|-- ValidationException
    AppException <|-- NotFoundException
    AppException <|-- DatabaseException
    MaintenanceService *-- MaintenanceQueue
    BookingService --> NotificationService
    MaintenanceService --> NotificationService
```

`AppException` derives from `std::runtime_error` → `std::exception`, so our
custom errors sit inside the standard exception hierarchy.

### Object ownership

| Object | Owner | How |
|---|---|---|
| `Database` | `main()` | one instance on the stack; everyone else holds a reference |
| Repositories, services | `main()` (an `AppContext` struct) | created once at startup, live for the whole program |
| `User` objects | the code that loaded them | `std::unique_ptr<User>` returned by `UserFactory` / `UserRepository` |
| `sqlite3_stmt*` | `Statement` | finalized in the destructor (RAII) |
| Entities (`Equipment`, `Booking`, …) | by value in `std::vector` / `std::optional` | cheap to copy, no manual memory |
