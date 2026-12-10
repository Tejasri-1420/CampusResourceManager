# =============================================================================
# Campus Resource & Lab Operations Manager - root build file
#
# Build targets
#   sqlite3_lib  : SQLite compiled from the official amalgamation (static lib)
#   crow_lib     : Crow + standalone Asio (header-only, INTERFACE target)
#   crm_core     : all business logic (models, services, repositories, db).
#                  It does NOT depend on Crow, so it can be unit-tested alone.
#   crm_server   : the web server executable (main.cpp + HTTP routes)
#   crm_tests    : GoogleTest unit tests (backend/tests)
# =============================================================================
cmake_minimum_required(VERSION 3.20)

project(CampusResourceManager
        VERSION 0.1.0
        DESCRIPTION "Campus Resource & Lab Operations Manager"
        LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)          # use -std=c++17, not -std=gnu++17
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # lets VS Code IntelliSense find headers
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(CRM_BUILD_TESTS "Build the unit tests" ON)

# On Windows + MinGW, link the C++ runtime statically so the .exe runs
# without needing MinGW DLLs on the PATH.
if(MINGW)
    add_link_options(-static)
endif()

find_package(Threads REQUIRED)

# -----------------------------------------------------------------------------
# Third-party dependencies (downloaded automatically on first configure)
# SOURCE_SUBDIR points at a folder that does not exist, which tells CMake:
# "download and unpack this, but do not run its own CMakeLists.txt".
# We then define small, predictable targets for each library ourselves.
# -----------------------------------------------------------------------------
include(FetchContent)

# Some Windows builds of CMake (e.g. the WinLibs/MinGW one) ship without a
# list of trusted HTTPS certificate authorities, so every download fails with
# "SSL peer certificate ... was not OK". Instead of turning verification off
# (unsafe), reuse the Mozilla CA bundle that Git for Windows installs.
# You can override this with -DCMAKE_TLS_CAINFO=<path-to-ca-bundle>.
if(WIN32 AND NOT DEFINED CMAKE_TLS_CAINFO)
    foreach(candidate
            "$ENV{ProgramFiles}/Git/mingw64/etc/ssl/certs/ca-bundle.crt"
            "$ENV{ProgramFiles}/Git/mingw64/ssl/certs/ca-bundle.crt"
            "$ENV{LOCALAPPDATA}/Programs/Git/mingw64/etc/ssl/certs/ca-bundle.crt")
        file(TO_CMAKE_PATH "${candidate}" candidate)  # C:\x -> C:/x
        if(EXISTS "${candidate}")
            set(CMAKE_TLS_CAINFO "${candidate}")
            message(STATUS "Using CA bundle for downloads: ${candidate}")
            break()
        endif()
    endforeach()
endif()
set(CMAKE_TLS_VERIFY ON)

FetchContent_Declare(asio
    URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR _no_cmake_)

FetchContent_Declare(crow
    URL https://github.com/CrowCpp/Crow/archive/refs/tags/v1.2.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR _no_cmake_)

FetchContent_Declare(sqlite3
    URL https://www.sqlite.org/2025/sqlite-amalgamation-3490100.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR _no_cmake_)

FetchContent_MakeAvailable(asio crow sqlite3)

# --- SQLite ------------------------------------------------------------------
add_library(sqlite3_lib STATIC ${sqlite3_SOURCE_DIR}/sqlite3.c)
target_include_directories(sqlite3_lib SYSTEM PUBLIC ${sqlite3_SOURCE_DIR})
target_compile_definitions(sqlite3_lib PRIVATE
    SQLITE_THREADSAFE=1           # Crow handles requests on several threads
    SQLITE_DEFAULT_FOREIGN_KEYS=1 # enforce FOREIGN KEY constraints by default
    SQLITE_OMIT_LOAD_EXTENSION)
target_link_libraries(sqlite3_lib PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# --- Crow (+ standalone Asio) ------------------------------------------------
add_library(crow_lib INTERFACE)
target_include_directories(crow_lib SYSTEM INTERFACE
    ${crow_SOURCE_DIR}/include
    ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(crow_lib INTERFACE ASIO_STANDALONE)
target_link_libraries(crow_lib INTERFACE Threads::Threads)
if(WIN32)
    target_compile_definitions(crow_lib INTERFACE _WIN32_WINNT=0x0A00) # Windows 10+
    target_link_libraries(crow_lib INTERFACE ws2_32 mswsock)
endif()

# -----------------------------------------------------------------------------
# Our code
# -----------------------------------------------------------------------------
set(CRM_WARNINGS -Wall -Wextra -Wpedantic)

# crm_core = every .cpp under backend/src except main.cpp and routes/
file(GLOB_RECURSE CRM_CORE_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_SOURCE_DIR}/backend/src/*.cpp)
list(FILTER CRM_CORE_SOURCES EXCLUDE REGEX ".*/backend/src/main\\.cpp$")
list(FILTER CRM_CORE_SOURCES EXCLUDE REGEX ".*/backend/src/routes/.*")

add_library(crm_core STATIC ${CRM_CORE_SOURCES})
target_include_directories(crm_core PUBLIC ${CMAKE_SOURCE_DIR}/backend/include)
target_link_libraries(crm_core PUBLIC sqlite3_lib)
target_compile_options(crm_core PRIVATE ${CRM_WARNINGS})
target_compile_definitions(crm_core PUBLIC
    CRM_VERSION="${PROJECT_VERSION}"
    CRM_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# crm_server = main.cpp + HTTP route handlers (the only code that knows Crow)
file(GLOB_RECURSE CRM_ROUTE_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_SOURCE_DIR}/backend/src/routes/*.cpp)
add_executable(crm_server ${CMAKE_SOURCE_DIR}/backend/src/main.cpp ${CRM_ROUTE_SOURCES})
target_link_libraries(crm_server PRIVATE crm_core crow_lib)
target_compile_options(crm_server PRIVATE ${CRM_WARNINGS})

# -----------------------------------------------------------------------------
# Demo programs: one small executable per file in backend/demos/, for
# syllabus topics that don't belong inside the web application.
# -----------------------------------------------------------------------------
option(CRM_BUILD_DEMOS "Build the syllabus demo programs" ON)
if(CRM_BUILD_DEMOS)
    file(GLOB CRM_DEMO_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/backend/demos/*.cpp)
    foreach(demo_source ${CRM_DEMO_SOURCES})
        get_filename_component(demo_name ${demo_source} NAME_WE)
        add_executable(demo_${demo_name} ${demo_source})
        target_link_libraries(demo_${demo_name} PRIVATE crm_core)
        target_compile_options(demo_${demo_name} PRIVATE ${CRM_WARNINGS})
    endforeach()
endif()

# -----------------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------------
if(CRM_BUILD_TESTS)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_subdirectory(backend/tests)
endif()
