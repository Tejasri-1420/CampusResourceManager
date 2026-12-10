# IT23304 OOP Syllabus → Project Mapping

Each row says where a topic is (or will be) implemented. A topic is marked ✅
only when its code compiles **and** a test or demo exercises it. The "Proof"
column names that test or demo:

```bash
ctest --preset dev                                              # all tests
./build/dev/bin/crm_tests --gtest_filter=MaintenanceQueueTest.*  # one suite
./build/dev/bin/demo_memory_and_lifetime                        # one demo
```

Legend: ⏳ planned · ✅ implemented and tested · 🧪 supporting demo in `backend/demos/`

Paths are relative to `backend/include/` (headers) or `backend/src/` (.cpp).

## Unit I — Overview of OOP, Classes and Objects

| Topic | Where | How it is used | Proof | Status |
|---|---|---|---|---|
| OOP concepts | `models/` | encapsulation (private fields + validating constructors), abstraction (`TimeSlot::overlaps`), inheritance (`PersistentEntity` → `User` → roles), polymorphism (`dashboardWidgets()`) | all model tests | ✅ |
| Procedure vs. object-oriented | `demos/procedural_vs_oop.cpp` | the same lab-clash check written with bare structs + ints vs. `TimeSlot`/`Booking`/exceptions | `demo_procedural_vs_oop` | 🧪 ✅ |
| Tokens | `demos/tokens_and_casts.cpp` | one statement broken into keywords, identifiers, operators, literals, punctuators | `demo_tokens_and_casts` | 🧪 ✅ |
| Classes & objects | `models/*.hpp` | `Equipment`, `Lab`, `Booking`, `MaintenanceRequest`, `Notification`, `AuditLog`, `User`, `DateTime`, `TimeSlot` | every `*Test` suite | ✅ |
| Data members / member functions | `Equipment::quantityTotal_`, `Equipment::isBookable()`, `Booking::approve()` | | `EquipmentTest.*`, `BookingStateTest.*` | ✅ |
| private / public members | every model class | data private, operations public | compile-time | ✅ |
| static data members | `User::liveObjects_` (`inline static std::atomic<int>`), `static constexpr` limits (`Equipment::kMaxQuantity`, `Lab::kMaxCapacity`, `Equipment::kCsvHeader`) | | `UserLifetimeTest.*` | ✅ |
| static member functions | `DateTime::parse()`/`now()`, `Lab::parseClockTime()`, `Equipment::readCsv()`/`writeCsv()`/`fromCsvFields()`, `AppConfig::fromEnvironment()` | named constructors / helpers | `LabTest.ClockTimeConversion`, `EquipmentCsvTest.*` | ✅ |
| inline functions | `util/StringUtils.hpp` (`trim`, `toLower`, `toUpper`, `parseInteger`), getters, `Equipment::operator!`, `TimeSlot::overlaps` | | many | ✅ |
| friend functions | `operator<<`/`operator>>` for `DateTime` and `Equipment`; `intersect()` + `operator<<` for `TimeSlot`; `operator<<` for `User`, `Lab`, `Booking`, `MaintenanceRequest`, `AuditLog` | read private fields without public setters | `TimeSlotTest.IntersectReturnsSharedPartOrNothing`, `EquipmentCsvTest.*` | ✅ |
| const member functions | all getters, `User::can() const`, `Booking::overlapsWith() const`, `Equipment::canTransitionTo() const` | | compile-time (called on `const` objects) | ✅ |
| Constructors | every entity validates in its constructor; member initializer lists; default arguments (`Lab(..., openTime = "08:00", ...)`, `Booking(..., createdAt = DateTime::now())`) | invalid objects can never exist | `*Test.ValidatesFields` | ✅ |
| Destructors | RAII everywhere: `~Database` closes the connection, `~Statement` finalizes the query, `~Transaction` rolls back if not committed; `User::~User` decrements the counter; protected non-virtual `~PersistentEntity` | | `TransactionTest.LeavingScopeWithoutCommitRollsBack`, `UserLifetimeTest.*` | ✅ |
| Move semantics (extra) | `Statement(Statement&&)` and move assignment with `std::exchange`; copying is `= delete` | | `DatabaseTest.MovedStatementStillWorks`, `StatementOwnershipRules` | ✅ |
| `this` pointer | setters return `*this` (`Equipment& setName()`, `Lab& setCapacity()`), `operator+=` returns `*this`, `Booking::overlapsWith` checks `this == &other` | | `EquipmentTest.SettersValidateAndChain`, `BookingOverlapTest.*` | ✅ |
| Pointers | pointer arithmetic over a `new int[]` array; `User*` via `unique_ptr::get()`; pointer `dynamic_cast`; `sqlite3*` handles in Phase 3 | | `demo_memory_and_lifetime`, `UserFactoryTest.*` | ✅ |
| User-defined types | 8 `enum class` types (`models/Enums.hpp`), `DateTime`, `TimeSlot`, `struct UserData`, `struct EquipmentCsvImport` | | `EnumTest.*` | ✅ |
| ADT | `MaintenanceQueue` (push/pop/top only; heap hidden), `TimeSlot` (invariant start < end), `DateTime` (stores minutes, exposes calendar fields) | | `MaintenanceQueueTest.*`, `TimeSlotTest.*` | ✅ |

## Unit II — Overloading

| Topic | Where | How | Proof | Status |
|---|---|---|---|---|
| Function overloading | `EquipmentRepository::search(long long id)` / `search(const std::string& text)` / `search(const std::string& text, const std::string& category)`; `Statement::bind()` with 7 overloads; 8 × `toString(...)` in `models/Enums.hpp`; `toCsvField` overload set | the argument types select the function | `SeededDatabaseTest.EquipmentSearchOverloads`, `DatabaseTest.BindOverloadsRoundTripEveryType` | ✅ |
| Operator overloading — fundamentals & restrictions | see the section at the end of this file | | — | ✅ |
| Member operator functions | `DateTime::operator== < + += -`; `Equipment::operator! += -= == !=`; `MaintenanceRequest::operator++` (prefix & postfix); `TimeSlot::operator==` | left operand is `*this` | `DateTimeTest.*`, `EquipmentTest.StockOperatorsChainAndValidate` | ✅ |
| Global operator functions | `operator!= > <= >=` and `operator+(long long, const DateTime&)` in `DateTime.hpp`; `operator<(const Equipment&, const Equipment&)` used by `std::sort` | | `EquipmentTest.EqualityIsByAssetTagAndSortingIsByName` | ✅ |
| `<<` stream insertion | `DateTime`, `TimeSlot`, `User` (polymorphic), `Equipment` (CSV row), `Lab`, `Booking`, `MaintenanceRequest`, `AuditLog` | | `*.StreamInsertion*` tests | ✅ |
| `>>` stream extraction | `DateTime` (two words), `Equipment` (one CSV line); both set `failbit` on bad input and leave the target unchanged | | `DateTimeTest.StreamInsertionAndExtraction`, `EquipmentCsvTest.ExtractionFailureSetsFailbitAndKeepsTarget` | ✅ |
| Unary operators | `Equipment::operator!()` (= "cannot be booked"); `MaintenanceRequest::operator++()` prefix and `operator++(int)` postfix (escalate priority) | | `EquipmentTest.NotOperatorMeansNotBookable`, `MaintenanceRequestTest.P*Increment*` | ✅ |
| Binary operators | `DateTime + minutes`, `DateTime - DateTime`, `Equipment += units`, `Equipment -= units`, `==`, `<` | | `DateTimeTest.*`, `EquipmentTest.*` | ✅ |
| Dynamic memory management | `new`/`delete`, `new[]`/`delete[]`, leak caused by an exception, fix with `std::make_unique`; app code: `createUser()` returns `std::unique_ptr<User>` | | `demo_memory_and_lifetime`, `UserLifetimeTest.*` | ✅ |

## Unit III — Inheritance and Polymorphism

| Topic | Where | How | Proof | Status |
|---|---|---|---|---|
| Base & derived classes | `PersistentEntity` → all 7 entity classes; `User` → `Student`, `Faculty`, `Technician`, `Admin` | | `PersistentEntityTest.*`, `UserFactoryTest.*` | ✅ |
| Multilevel inheritance | `PersistentEntity` → `User` → `Student` | | `UserFactoryTest.*` | ✅ |
| protected members | `User::fullName_` etc.; protected virtual `User::printDetails()`; protected ctor/dtor of `PersistentEntity`; protected `c` of `std::priority_queue` used by `MaintenanceQueue` | | `UserStreamTest.*`, `MaintenanceQueueTest.InPriorityOrderDoesNotChangeTheQueue` | ✅ |
| public inheritance | `class Student final : public User`, `class Equipment : public PersistentEntity` | "is-a" | compile-time | ✅ |
| private inheritance | `services/MaintenanceQueue.hpp`: `class MaintenanceQueue : private std::priority_queue<...>` with `using Base::empty; using Base::size; using Base::top;` | "implemented-in-terms-of"; outside code can't bypass our validated `push()` | `MaintenanceQueueTest.*` | ✅ |
| protected inheritance | `repositories/Repository.hpp`: `class AppendOnlyRepository<Entity, Key> : protected Repository<Entity, Key>` re-publishes only `append`/`find*`/`count` with `using`; `AuditLogRepository` derives from it | `update()`/`remove()` on audit logs don't compile | `AuditLogRepositoryTypeTest.ProtectedInheritanceHidesUpdateAndRemove` (static_assert) | ✅ |
| Ctors/dtors in derived classes | `Student(...) : User(...)`, `User(...) : PersistentEntity(id)`; order printed by `demo_memory_and_lifetime` (base → members → derived, reverse on destruction) | | `demo_memory_and_lifetime`, `UserLifetimeTest.FailedConstructionDoesNotChangeTheCounter` | ✅ |
| Relationships in a hierarchy | non-virtual `User::can()` calls virtual `permissions()`; `Student::printDetails` calls `User::printDetails` | | `UserPermissionsTest.*` | ✅ |
| Compile-time polymorphism | function overloading, operator overloading, templates | resolved by the compiler | `CsvTest.*`, `EnumTest.*` | ✅ |
| Runtime polymorphism | `std::vector<std::unique_ptr<User>>` → `user->dashboardWidgets()` | resolved through the vtable | `UserPolymorphismTest.VirtualFunctionsDispatchToTheRealRole` | ✅ |
| Virtual functions / virtual destructor | `User`; `Tracer` in the demo | | `UserLifetimeTest.*`, demo step 2 | ✅ |
| Abstract class / pure virtual | `User::role() = 0`, `permissions() = 0`, `dashboardWidgets() = 0` | | compile-time | ✅ |

## Unit IV — Templates and STL

| Topic | Where | How | Proof | Status |
|---|---|---|---|---|
| Function templates | `src/models/Enums.cpp`: `nameOf<Enum, N>()`, `valueOf<Enum, N>()`; `util/Csv.hpp`: `toCsvField<T>()` | | `EnumTest.*`, `CsvTest.*` | ✅ |
| Overloaded function templates | `util/Csv.hpp`: `toCsvField(const T&)` + `toCsvField(const std::optional<T>&)` + non-template `toCsvField(const std::string&)`, `(const char*)`, `(bool)` | the compiler picks the most specific match | `CsvTest.OverloadedTemplatesPickTheRightVersion` | ✅ |
| Variadic template (extra) | `util/Csv.hpp`: `csvRow(first, rest...)` with a C++17 fold expression | | `CsvTest.CsvRowJoinsAnyNumberOfFields` | ✅ |
| Class templates | `repositories/Repository.hpp`: `Repository<Entity, Key>` (abstract class template: shared findById/findAll/findPage/count/remove, derived classes supply `mapRow`/`insert`/`update`); `repositories/Page.hpp`: `Page<T, PageSize>` | one implementation for 7 repositories, including the move-only `std::unique_ptr<User>` | `PagingWithNonTypeTemplateParameter`, `FindAllByIdBuildsAMap` | ✅ |
| Member function templates | `Repository::findPage<PageSize = 20>()`, `Statement::bind(int, const std::optional<T>&)`, `Statement::bindAll(values...)` | | `DatabaseTest.BindOverloadsRoundTripEveryType` | ✅ |
| SFINAE (extra) | `entityId()` overloads in `Repository.hpp` (`decltype(entity.id())`); detection idiom in `test_repositories.cpp` | | `FindAllByIdBuildsAMap` | ✅ |
| Non-type template parameters | `src/models/Enums.cpp`: `NameTable<Enum, N>`; `Page<T, std::size_t PageSize>` with `static_assert(PageSize > 0 && PageSize <= 100)` | sizes fixed at compile time | `EnumTest.*`, `PagingWithNonTypeTemplateParameter` | ✅ |
| Default template arguments | `Repository<Entity, Key = long long>`, `AppendOnlyRepository<Entity, Key = long long>`, `Page<T, PageSize = 20>`, `findPage<PageSize = 20>()` | | `PagingWithNonTypeTemplateParameter` (checks `kPageSize == 20`) | ✅ |
| Templates & inheritance | `EquipmentRepository : public Repository<models::Equipment>` (and 5 more), `AuditLogRepository : public AppendOnlyRepository<AuditLog>`, `MaintenanceQueue : private std::priority_queue<...>`; inherited constructors (`using Repository::Repository;`) | | all `*Repository` tests | ✅ |
| friend & static in templates | static: `inline static std::atomic<std::size_t> queriesExecuted_` gives every `Repository<X>` its own counter. friend: `operator<<` defined inside `Page<T, N>` | | `EachRepositoryTypeHasItsOwnStaticCounter`, `PagingWithNonTypeTemplateParameter` | ✅ |
| friend class (extra) | `Statement` constructor is private; `friend class Database;` so only `Database::prepare()` can create one. `Database` is a friend of `Transaction`'s savepoint counter | | `DatabaseTest.*` | ✅ |
| Namespaces | `crm::core`, `crm::models`, `crm::services`, `crm::exceptions`, `crm::util`; anonymous namespaces for file-private helpers | | everywhere | ✅ |
| Casting | `static_cast` (enum ↔ int in `MaintenanceRequest::operator++`), `dynamic_cast` (`UserFactory.cpp::toUserData`), `reinterpret_cast<const char*>(sqlite3_column_text(...))` in `Statement::columnText`, `const_cast` (demo) | | `demo_tokens_and_casts`, `UserFactoryTest.*`, `DatabaseTest.BindOverloadsRoundTripEveryType` | ✅ |
| STL containers | `std::vector` (bookings, equipment, events), `std::list` (`MaintenanceService::worklist()`: `list::sort` + O(1) `splice`), `std::map` (`Repository::findAllById()`, `BookingRepository::equipmentUnitsInUseAt()`, `NameLookup`), `std::priority_queue` (`MaintenanceQueue`, used by `MaintenanceService::queue()/nextOpen()`), `std::set` (permissions), `std::array`, `std::pair`, `std::optional` | | `MaintenanceServiceTest.WorklistIsAStdListWithWorkInProgressFirst`, `FindAllByIdBuildsAMap`, `MaintenanceServiceTest.QueueIsMostUrgentFirst` | ✅ |
| STL algorithms (extra) | `std::sort` (sweep line, queue snapshot, equipment by name), `std::all_of`, `std::find_if_not`, `std::transform` | | | ✅ |
| `std::string` | all text fields; `util/StringUtils.hpp` | | | ✅ |

## Unit V — I/O, File I/O and Exceptions

| Topic | Where | How | Proof | Status |
|---|---|---|---|---|
| C++ streams & stream classes | `std::ostream`/`std::istream` overloads; `std::ostringstream` (`DateTime::toString`, `Lab::formatClockTime`), `std::istringstream`/`std::stringstream` in tests; `Equipment::readCsv(std::istream&)` works with any input stream | stream class hierarchy: `ifstream` IS-A `istream` | `CsvFileTest.EquipmentExportAndImportThroughFileStreams` | ✅ |
| Formatted I/O | `std::setfill('0')` + `std::setw(n)` (`DateTime::toString`, `Lab::formatClockTime`), `std::left` + `std::setw` (tokens demo); Phase 6: `setprecision`/`fixed` in reports | | `DateTimeTest.ParsesAndFormatsRoundTrip` | ✅ |
| File classes & operations | `util/Csv.cpp`: `writeCsvFile()` (`std::ofstream`, `std::ios::trunc`, creates folders with `std::filesystem`), `readCsvFile()` (`std::ifstream` + `std::getline`); `database/DatabaseInitializer.cpp`: `readTextFile()` reads `schema.sql` through `rdbuf()` | | `CsvFileTest.*`, `SchemaCreatesAllTablesAndSetsVersion` | ✅ |
| User-defined exceptions | `exceptions/AppException.hpp`: `BookingConflictException`, `EquipmentUnavailableException`, `UnauthorizedAccessException`, `InvalidUserException`, `ValidationException`, `NotFoundException`, `InvalidStateTransitionException`, `DatabaseException` → `ConstraintViolationException` (3 levels deep) | each carries an HTTP status | `ExceptionTest.*`, `SeededDatabaseTest.ForeignKeysBlockOrphansAndProtectReferencedRows` | ✅ |
| try / catch / throw | thrown by every validating constructor; caught in `Equipment::readCsv` (per line), `operator>>`, `main.cpp` | | `EquipmentCsvTest.ReadCsvKeepsGoodRowsAndReportsBadOnes` | ✅ |
| Rethrowing | `Database::Database()`: `catch (...) { sqlite3_close(handle_); throw; }` (a constructor that fails must clean up itself, because its destructor won't run); `Transaction::Transaction()` likewise; `throw;` in `bookAndRethrow()` (test); exception translation in `DateTime::parse()` and `writeCsvFile()` | | `ExceptionTest.RethrowPreservesTheOriginalExceptionType`, `TransactionTest.ExceptionRollsBackEverything` | ✅ |
| Destructors that must not throw | `Transaction::~Transaction()` swallows rollback errors with `catch (...)`, because it may run while another exception is already being thrown | | `TransactionTest.*` | ✅ |
| Standard exception hierarchy | `AppException : std::runtime_error : std::exception`; `std::logic_error`/`std::invalid_argument` for programming errors (`PersistentEntity::assignId`); `std::ios_base::failure` from streams with `exceptions()` enabled | | `ExceptionTest.CatchOrderMostDerivedFirst`, `PersistentEntityTest.*` | ✅ |

---

## Further uses added in Phase 4a (authentication and HTTP layer)

| Topic | Where | How | Proof |
|---|---|---|---|
| Runtime polymorphism visible in the API | `routes/JsonMappers.cpp::profileJson()` calls the virtual `permissions()`, `dashboardWidgets()` and `maxActiveBookings()` | `GET /api/auth/me` returns different widgets for a Student and an Admin through the same code | `ApiTest.MeNeedsALoginAndReturnsRoleSpecificData` |
| Function template + catch order | `routes/Http.hpp::guarded<Handler>()` catches `ConstraintViolationException` → `DatabaseException` → `AppException` → `std::exception`, most specific first | every route turns exceptions into JSON | `ApiTest.RegisterLogsInAndDuplicatesGiveSafeMessages` |
| Composition ("has-a") and member initialisation order | `core/ApplicationContext.hpp` owns 8 repositories, the hasher, the throttle and the service, declared in dependency order | | every `ContextTest` |
| Class used as a template argument | `crow::App<SecurityHeaders>` (Crow middleware) | adds security headers to every response | `SecurityHeadersTest.MiddlewareAddsBrowserProtections` |
| `std::map` + `std::mutex` | `security/LoginThrottle.hpp`: `std::map<std::string, Attempts>` guarded by `std::lock_guard` | brute-force protection | `LoginThrottleTest.*` |
| Static local + `std::call_once` | `security/Crypto.cpp::ensureSodiumInitialized()` | libsodium initialised exactly once across threads | `CryptoTest.*` |
| `std::function` (callable as a parameter) | `LoginThrottle::NowFunction` (injectable clock), `AppConfig::EnvLookup` | lets tests control time and environment | `LoginThrottleTest.LocksAfterTooManyFailuresThenUnlocks` |
| `reinterpret_cast` (second real use) | `Crypto.cpp::sha256Hex()`: `const char*` → `const unsigned char*` for libsodium | | `CryptoTest.Sha256MatchesTheOfficialTestVector` |
| Custom exception (new) | `TooManyRequestsException` (429) | | `AuthServiceTest.RepeatedFailuresLockTheAccountEvenForTheRightPassword` |

## Further uses added in Phase 4b (business services)

| Topic | Where | How | Proof |
|---|---|---|---|
| Function overloading at the service level | `InventoryService::search(user, id)` / `search(user, text)` / `search(user, text, category)`; the API picks one from the query string | | `ResourceServiceTest.EveryoneCanSearchWithTheOverloads` |
| Unary `operator!` in real business logic | `BookingService::bookableUnits()`: `if (!item) throw EquipmentUnavailableException(...)` | | `BookingServiceTest.DamagedRetiredOrInRepairEquipmentCannotBeBooked` |
| Prefix `operator++` in real business logic | `MaintenanceService::escalate()`: `++ticket;` | | `MaintenanceServiceTest.EscalationUsesTheIncrementOperator` |
| `std::list` | `MaintenanceService::worklist()` | two lists sorted with `list::sort`, then joined with O(1) `splice()` (nodes relinked, nothing copied) | `MaintenanceServiceTest.WorklistIsAStdListWithWorkInProgressFirst` |
| `std::priority_queue` in use | `MaintenanceService::queue()` / `nextOpen()` build a `MaintenanceQueue` (binary heap) and `pop()` the most urgent ticket in O(log n) | | `MaintenanceServiceTest.NextOpenTicketIsTheMostUrgentUnassignedOne` |
| Function template taking a lambda | `routes/JsonMappers.hpp::jsonList(container, toJson)`, used with `std::vector` AND `std::list` | one template, any container | `ResourceApiTest.*` |
| Exception translation (catch + throw a new one) | `InventoryService::remove()` / `LabService::remove()` turn a raw FK `ConstraintViolationException` into advice ("Retire it instead") | | `ResourceServiceTest.DeletingEquipmentWithHistoryGivesAdvice` |
| RAII transactions in business logic | `BookingService::create()/approve()`, `MaintenanceService::report()/resolve()`: a `database::Transaction` that rolls back automatically if anything throws | | `BookingServiceTest.ConflictIsDetectedAndNothingIsSaved`, `ApprovalRechecksAvailability` |
| Runtime polymorphism driving a rule | `BookingService::create()` uses the virtual `actor.maxActiveBookings()` | | `BookingServiceTest.ActiveBookingLimitComesFromTheRole` |
| STL algorithm with a lambda | `std::copy_if` + `std::back_inserter` in `BookingService::listPendingApprovals()` | | `BookingServiceTest.ListsRespectRoles` |

## Further uses added in Phase 6 (reports and exports)

| Topic | Where | How | Proof |
|---|---|---|---|
| Abstract class + runtime polymorphism (second hierarchy) | `services/ReportWriter.hpp`: abstract `ReportWriter` with pure virtual `write()`, `extension()`, `contentType()`; `CsvReportWriter` and `TextReportWriter` derive from it; `ReportService::exportReport()` only holds a `std::unique_ptr<ReportWriter>` | the output format is chosen at runtime | `ReportWriterTest.FactoryPicksTheSubclassAtRuntime` |
| Factory function returning `unique_ptr<Base>` | `ReportWriter::forFormat("csv"/"txt")` (static member function) | dynamic memory owned by a smart pointer | same |
| Formatted output (`<iomanip>`) | `TextReportWriter::write()`: `std::setw`, `std::left`, `std::right` align every column; `formatNumber()`: `std::fixed` + `std::setprecision` | | `ReportWriterTest.TextAlignsColumnsWithSetw`, `FormatNumberUsesFixedPrecision` |
| Stream classes: one function, many streams | `write(const ReportTable&, std::ostream&)` fills a `std::ostringstream` (HTTP download) and is tested with `std::ostringstream`; `ReportArchive` writes with `std::ofstream` | | `ReportArchiveTest.SavesTheFileAndCannotEscapeTheFolder` |
| File output (binary mode, exceptions on) | `services/ReportArchive.cpp`: `std::ofstream` opened with `std::ios::binary \| std::ios::trunc`, `exceptions(failbit \| badbit)`, `ios_base::failure` translated to `runtime_error` | archived copy of every export | `ReportExportApiTest.ExportDownloadsArchivesAndAudits` |
| Function overloading (member) | `AuditTrail::record(actor, action, entityType, entityId, details)` and `record(actor, action, details)` | | `ReportExportApiTest.ExportDownloadsArchivesAndAudits` |
| Function templates over enums | `ReportRoutes.cpp`: `countsJson<Enum>()` and `numbersJson<Enum>()` | | `ReportExportApiTest.ReportEndpoints` |
| STL `std::map` as an accumulator | `ReportService::usage()/maintenance()/inventory()`: `std::map<long long, EquipmentUsage>`, `std::map<Priority, std::pair<double,int>>` with structured bindings | | `ReportsTest.*` |

## Further uses added in Phase 5a (analytics for the dashboards)

| Topic | Where | How | Proof |
|---|---|---|---|
| Function template with a deduced return type | `util/Algorithms.hpp::countBy(container, keyFunction)` returns `std::map<Key, int>`, where `Key` is deduced from what the lambda returns (`decltype` + `std::decay_t`). Used 4× in `ReportService::summary()` with different element and key types | | `CountByTest.CountsAnyContainerByAnyKey`, `ReportServiceTest.SummaryCountsTheSeedData` |
| Function template over enums | `ReportRoutes.cpp::countsJson<Enum>()` turns any `std::map<Enum,int>` into JSON, using the right `toString()` overload for each enum | | `ReportApiTest.SummaryUtilizationAndAuditEndpoints` |
| Friend function in real analytics | `ReportService::labUtilization()` uses `intersect(TimeSlot, TimeSlot)` to count only the part of a booking inside the reporting window | | `ReportServiceTest.LabUtilizationUsesOpeningHours` |
| Runtime polymorphism shown in the UI | `frontend/js/pages/dashboard.js` draws the widgets named by `User::dashboardWidgets()`: four roles, four different dashboards, one page | | checked in the browser for all 4 roles |

---

## Operator overloading: fundamentals and restrictions

**What it is.** Giving an existing C++ operator a meaning for your own class.
`a + b` is just a call to a function named `operator+`.

**Member vs. global.**
- As a **member** (`DateTime::operator+(long long)`) the left operand is
  always `*this`.
- As a **global/non-member** function (`operator+(long long, const DateTime&)`)
  both operands are parameters. This is required when the left operand is not
  our class (`60 + dt`, or `std::cout << dt`). It's often made a `friend`
  when it needs private data.

**Restrictions (rules of the language):**
1. These cannot be overloaded: `::` `.` `.*` `?:` `sizeof` `typeid`
   `alignof`, and the cast keywords.
2. You cannot invent new operators (there is no `operator**`).
3. You cannot change an operator's **arity** (number of operands),
   **precedence** or **associativity**. `a + b * c` always multiplies first.
4. At least one operand must be a user-defined type. You cannot redefine
   `int + int`.
5. `=`, `()`, `[]` and `->` must be member functions.
6. Overloaded `&&`, `||` and `,` lose their special evaluation order
   (short-circuiting). That's why this project does **not** overload `&&` for
   "overlaps". `TimeSlot::overlaps()` is used instead.
7. Prefix and postfix `++` are told apart by a dummy `int` parameter:
   `operator++()` is prefix, `operator++(int)` is postfix
   (`MaintenanceRequest`).

**Good practice followed here:** operators keep their natural meaning (`<` is
"comes before", `+=` adds and returns `*this`), and related operators are
defined from each other (`!=` uses `==`, `>` uses `<`).
