# LabOps - Campus Resource & Lab Operations Manager
#
# Targets:
#   labops_core  : all our C++ classes (everything in backend/src except main.cpp)
#   labops       : the web server program
#   labops_tests : unit tests (GoogleTest)
#
# Libraries are downloaded automatically the first time you run cmake.
cmake_minimum_required(VERSION 3.20)
project(LabOps VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(MINGW)
    add_link_options(-static)   # the .exe then runs without extra MinGW DLLs
endif()

find_package(Threads REQUIRED)
include(FetchContent)

# Some Windows builds of CMake have no list of trusted HTTPS certificates,
# so reuse the one that comes with Git for Windows.
if(WIN32 AND NOT DEFINED CMAKE_TLS_CAINFO)
    file(TO_CMAKE_PATH "$ENV{ProgramFiles}/Git/mingw64/etc/ssl/certs/ca-bundle.crt" git_ca)
    if(EXISTS "${git_ca}")
        set(CMAKE_TLS_CAINFO "${git_ca}")
    endif()
endif()

# --- Downloaded libraries ----------------------------------------------------
# SOURCE_SUBDIR _none_ means "just download and unpack, don't build it yet".
FetchContent_Declare(asio
    URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR _none_)
FetchContent_Declare(crow
    URL https://github.com/CrowCpp/Crow/archive/refs/tags/v1.2.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR _none_)
FetchContent_Declare(sqlite3
    URL https://www.sqlite.org/2025/sqlite-amalgamation-3490100.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR _none_)
FetchContent_MakeAvailable(asio crow sqlite3)

# SQLite: the whole database engine is one C file
add_library(sqlite3_lib STATIC ${sqlite3_SOURCE_DIR}/sqlite3.c)
target_include_directories(sqlite3_lib SYSTEM PUBLIC ${sqlite3_SOURCE_DIR})
target_compile_definitions(sqlite3_lib PRIVATE SQLITE_THREADSAFE=1)
target_compile_options(sqlite3_lib PRIVATE -w)   # not our code: hide its warnings
target_link_libraries(sqlite3_lib PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# Crow web framework (header-only) + Asio networking (header-only)
add_library(crow_lib INTERFACE)
target_include_directories(crow_lib SYSTEM INTERFACE
    ${crow_SOURCE_DIR}/include ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(crow_lib INTERFACE ASIO_STANDALONE)
target_link_libraries(crow_lib INTERFACE Threads::Threads)
if(WIN32)
    target_compile_definitions(crow_lib INTERFACE _WIN32_WINNT=0x0A00)
    target_link_libraries(crow_lib INTERFACE ws2_32 mswsock)
endif()

# libsodium: used only to hash passwords safely
add_library(sodium_lib INTERFACE)
if(MINGW)
    FetchContent_Declare(sodium
        URL https://download.libsodium.org/libsodium/releases/libsodium-1.0.20-mingw.tar.gz
        URL_HASH SHA256=01FB81C10AE3D249BFE5890CE59544571469E16691994AB6702A531533C6D726
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR _none_)
    FetchContent_MakeAvailable(sodium)
    set(SODIUM_ROOT ${sodium_SOURCE_DIR}/libsodium-win64)
    target_include_directories(sodium_lib SYSTEM INTERFACE ${SODIUM_ROOT}/include)
    target_link_libraries(sodium_lib INTERFACE ${SODIUM_ROOT}/lib/libsodium.a advapi32)
    target_compile_definitions(sodium_lib INTERFACE SODIUM_STATIC)
else()
    find_package(PkgConfig REQUIRED)                  # Linux: apt install libsodium-dev
    pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
    target_link_libraries(sodium_lib INTERFACE PkgConfig::SODIUM)
endif()

# --- Our code ------------------------------------------------------------------
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/backend/src/*.cpp)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_SOURCE_DIR}/backend/src/main.cpp)

add_library(labops_core STATIC ${CORE_SOURCES})
target_include_directories(labops_core PUBLIC ${CMAKE_SOURCE_DIR}/backend/include)
target_link_libraries(labops_core PUBLIC sqlite3_lib sodium_lib crow_lib)
target_compile_options(labops_core PRIVATE -Wall -Wextra)
# Lets the program find database/ and frontend/ without being told
target_compile_definitions(labops_core PUBLIC LABOPS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

add_executable(labops ${CMAKE_SOURCE_DIR}/backend/src/main.cpp)
target_link_libraries(labops PRIVATE labops_core)
target_compile_options(labops PRIVATE -Wall -Wextra)

# --- Tests -----------------------------------------------------------------------
option(LABOPS_TESTS "Build the unit tests" ON)
if(LABOPS_TESTS)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/backend/tests/*.cpp)
    add_executable(labops_tests ${TEST_SOURCES})
    target_link_libraries(labops_tests PRIVATE labops_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(labops_tests)
endif()
