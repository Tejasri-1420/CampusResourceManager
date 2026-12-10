# Testing

**516 automated tests, all passing** in both the Debug build and the optimised
Release build (Phase 7, 2026-12-10). The framework is **GoogleTest 1.15.2**,
downloaded automatically by CMake.

## How to run the tests

From the project folder, in PowerShell:

```powershell
cmake --preset dev               # configure (first time only)
cmake --build --preset dev       # compile the server and the tests
ctest --preset dev -j 8          # run every test, 8 at a time
```

Useful variations:

```powershell
.\build\dev\bin\crm_tests.exe --gtest_filter=BookingServiceTest.*      # one group
.\build\dev\bin\crm_tests.exe --gtest_filter=*Conflict*                # by name
.\build\dev\bin\crm_tests.exe --gtest_brief=1                          # failures only
cmake --preset release-tests; cmake --build --preset release-tests; ctest --preset release-tests -j 8   # optimised build
```

Every test gets its **own fresh in-memory SQLite database** loaded with
`schema.sql` + `seed.sql`, so tests never affect each other and never touch
`data/campus.db`.

## What kinds of tests there are

| Kind | Files | What it proves |
|---|---|---|
| Unit tests (models) | `test_users.cpp`, `test_equipment.cpp`, `test_lab.cpp`, `test_booking.cpp`, `test_maintenance.cpp`, `test_records.cpp`, `test_datetime.cpp`, `test_timeslot.cpp`, `test_exceptions_enums.cpp`, `test_csv.cpp` | Each class validates its own data; operators, state machines, stream and file I/O |
| Algorithm tests | `ConflictDetectionTest.*`, `MaintenanceQueueTest.*` (in the model test files) | Sweep-line conflict detection and the priority queue, incl. edge cases |
| Database tests | `test_setup.cpp`, `test_database.cpp`, `test_repositories.cpp` | CRUD through the repositories, transactions, foreign keys, CHECK rules |
| Security tests | `test_security.cpp` | Argon2id hashing, password policy, login throttling |
| Service tests | `test_auth_service.cpp`, `test_booking_service.cpp`, `test_maintenance_service.cpp`, `test_inventory_lab_services.cpp`, `test_reports.cpp` | The business rules, with real role objects |
| API tests | `test_api_*.cpp`, `test_report_exports.cpp` | Real HTTP requests through Crow (status codes, JSON, cookies, headers) |
| **Authorization matrix** | `test_authorization_matrix.cpp` | **255 cases**: 51 endpoints × (4 roles + not logged in) |
| **Robustness** | `test_robustness.cpp` | 156 malformed bodies, bad URLs, SQL/script injection, Unicode, forged cookies |
| **Concurrency** | `test_robustness.cpp`, `test_database.cpp` | 10 threads racing for 3 projectors: exactly 3 win |

## The brief's required test cases → the test that proves each one

### Authentication
| Case | Test(s) |
|---|---|
| Valid login | `AuthServiceTest.LoginStartsASessionAndStoresOnlyTheTokenHash`, `ApiTest.LoginSetsASecureSessionCookieAndNeverReturnsTheHash` |
| Invalid password | `AuthServiceTest.WrongPasswordAndUnknownEmailGiveTheSameError`, `ApiTest.WrongPasswordIs401WithAJsonError` |
| Invalid user | `AuthServiceTest.WrongPasswordAndUnknownEmailGiveTheSameError` (same message, so attackers can't discover emails), `AuthServiceTest.LoginDisabledAccountsCannotLogIn` |
| Unauthorized access | `AuthorizationMatrixTest.*` (all 255), `ApiTest.MeNeedsALoginAndReturnsRoleSpecificData`, `RobustnessTest.ForgedOrTamperedCookiesAreRejected` |
| Edge cases | `AuthServiceTest.RepeatedFailuresLockTheAccountEvenForTheRightPassword`, `ExpiredSessionsAreRejectedAndDeleted`, `DeactivationLogsOutImmediatelyAndBlocksLogin`, `ChangePasswordLogsOutEverywhere` |

### Equipment
| Case | Test(s) |
|---|---|
| Adding equipment | `SeededDatabaseTest.EquipmentInsertUpdateAndLookups`, `ResourceApiTest.OnlyAdminsManageEquipment` |
| Updating equipment | `SeededDatabaseTest.EquipmentInsertUpdateAndLookups`, `EquipmentTest.SettersValidateAndChain`, `EquipmentTest.StatusTransitionsFollowTheStateMachine` |
| Searching equipment | `SeededDatabaseTest.EquipmentSearchOverloads`, `ResourceServiceTest.EveryoneCanSearchWithTheOverloads`, `ResourceApiTest.EquipmentListShowsLiveStatusAndFilters` |
| Booking unavailable equipment | `BookingServiceTest.DamagedRetiredOrInRepairEquipmentCannotBeBooked`, `ConflictDetectionTest.NoUnitsMeansUnavailable`, `MaintenanceServiceTest.ReportedDamageBlocksNewBookings` |
| Edge cases | `EquipmentTest.ValidatesAndNormalisesFields`, `RobustnessTest.SqlInjectionTextIsStoredAsPlainText`, `RobustnessTest.UnicodeNamesWork` |

### Booking
| Case | Test(s) |
|---|---|
| Valid booking | `BookingServiceTest.StudentRequestStartsPendingAndIsNotified`, `StaffBookingsAreApprovedAutomatically`, `ResourceApiTest.BookingRequestApprovalAndNotificationFlow` |
| Overlapping booking | `BookingServiceTest.ConflictIsDetectedAndNothingIsSaved`, `ConflictDetectionTest.*` (6 tests), `TimeSlotTest.OverlapRulesAreSymmetric` |
| Booking an unavailable laboratory | `BookingServiceTest.LabMustBeOpenAndActive`, `ConflictDetectionTest.LabDoubleBookingIsRejected` |
| Unauthorized approval | `BookingServiceTest.ApprovalPermissions`, matrix rows `PUT /api/bookings/8/approve` |
| Booking cancellation | `BookingServiceTest.CancellationRules`, `BookingStateTest.CancellationRules` |
| Edge cases | back-to-back slots (`ConflictDetectionTest.EndAndStartAtTheSameMinuteFreeTheUnit`), midnight (`TimeSlotTest.OverlapAcrossMidnight`), quantity peaks (`PeakUsageIsUsedNotTheSimpleSum`), approval re-check (`ApprovalRechecksAvailability`), expiry (`UnapprovedRequestsExpireWhenTheirStartTimePasses`), simultaneous requests (`RobustnessTest.SimultaneousRequestsNeverOverbookTheLastUnits`) |

### Maintenance
| Case | Test(s) |
|---|---|
| Creating maintenance requests | `MaintenanceServiceTest.SeriousReportTakesEquipmentOutOfServiceAndAlertsTechnicians`, `MinorReportKeepsEquipmentBookable`, `SeededDatabaseTest.NewMaintenanceTicketGetsAnId` |
| Assigning technicians | `MaintenanceServiceTest.AssignmentRules`, `AcceptingPutsEquipmentUnderMaintenanceAndTellsTheReporter` |
| Updating repair status | `MaintenanceRequestTest.FullRepairLifecycle`, `MaintenanceServiceTest.OnlyTheAssigneeOrAdminCanWorkOnATicket`, `ResourceApiTest.MaintenanceFlowThroughTheApi` |
| Restoring equipment availability | `MaintenanceServiceTest.RepairPutsEquipmentBackInService`, `EquipmentStaysOutWhileAnotherTicketIsOpen`, `UnrepairableEquipmentIsRetired` |
| Priority | `MaintenanceQueueTest.*`, `MaintenanceServiceTest.QueueIsMostUrgentFirst`, `EscalationUsesTheIncrementOperator` |

### Database
| Case | Test(s) |
|---|---|
| Inserting records | `EmptyDatabaseTest.UserCreateWithPasswordHashAndCredentials`, `SeededDatabaseTest.EquipmentInsertUpdateAndLookups`, `BookingRoundTripKeepsResourceAndDecision` |
| Retrieving records | `SeededDatabaseTest.BookingQueriesByUserAndStatus`, `FindActiveOverlappingUsesTheSameRulesAsTimeSlot`, `MaintenanceRoundTripAndQueueFromDatabase` |
| Updating records | `EmptyDatabaseTest.UserInsertDisablesLoginAndUpdateSavesProfile`, `SeededDatabaseTest.EquipmentInsertUpdateAndLookups` |
| Deleting records | `ResourceServiceTest.DeletingEquipmentWithHistoryGivesAdvice` (deletes item 14, refuses item 4 which has history), lab deletion in `test_inventory_lab_services.cpp` |
| Foreign-key constraints | `SeededDatabaseTest.ForeignKeysBlockOrphansAndProtectReferencedRows`, `SqliteSmokeTest.InMemoryDatabaseEnforcesForeignKeys`, `DatabaseTest.OpensInMemoryWithForeignKeysOn` |
| Other constraints | `SeededDatabaseTest.BookingChecksRejectBadRows` (CHECK rules), `AuditLogRepositoryTypeTest.ProtectedInheritanceHidesUpdateAndRemove` + audit triggers, `TransactionTest.ThreadsTakingTurnsKeepEveryInsert` |

## Checks that aren't unit tests (done by hand in Phase 7)

| Check | Result |
|---|---|
| Release build (`-O3`) | 0 warnings in our code. SQLite's own file is compiled with `-w` because GCC reports a known false positive in it |
| All tests on the optimised build | 516/516 pass (`release-tests` preset) |
| Fresh clone from GitHub → configure → build → test | Passes on a clean folder (see PROJECT_LOG) |
| Linux build + all tests | GitHub Actions on every push (`.github/workflows/ci.yml`) |
| Browser sweep: every page as every role | 33 page visits: pages a role may use load with no errors; the others show "no access"; no console errors |
| Source scan | No `innerHTML`/`eval`/inline scripts in the frontend; every SQL value is bound with `?`; no `system`/`strcpy`/`sprintf`/`rand` in the backend; no secrets or databases in git |

## Bugs found by the Phase 7 tests

| Bug | Found by | Fix |
|---|---|---|
| `GET /api/equipment?labId=<unknown>` returned an empty list instead of 404 | `RobustnessTest.BadPathAndQueryValuesAreRejectedCleanly` | `InventoryService::listByLab` now checks the lab exists |
| Release build warning inside SQLite | release build | warnings off for the third-party target only |
| Finished bookings still counted towards a student's 3-booking limit until a list page refreshed their status | rehearsing the demo (Phase 8) | `BookingService::create` refreshes statuses before counting; regression test `BookingServiceTest.FinishedBookingsDoNotCountTowardsTheLimit` |
