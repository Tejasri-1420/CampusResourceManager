# backend/tests/CMakeLists.txt
# Every test_*.cpp file in this folder becomes part of one test executable.
file(GLOB CRM_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

add_executable(crm_tests ${CRM_TEST_SOURCES})
target_link_libraries(crm_tests PRIVATE crm_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(crm_tests DISCOVERY_TIMEOUT 30)
