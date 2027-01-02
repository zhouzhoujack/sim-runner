cmake_minimum_required(VERSION 3.16)

project(smoke_test LANGUAGES CXX)

if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

include(CTest)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

get_filename_component(SIM_RUNNER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
if(NOT DEFINED SIM_RUNNER_OUTPUT_DIR)
    set(SIM_RUNNER_OUTPUT_DIR "${SIM_RUNNER_ROOT}/build" CACHE PATH "Smoke test runtime output directory")
endif()

include("/home/hz/toolchain/cmake/toolchain.cmake")

find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)
find_package(Threads REQUIRED)
find_package(GTest REQUIRED)

add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)

add_library(runner SHARED IMPORTED GLOBAL)
set_target_properties(runner PROPERTIES
    IMPORTED_LOCATION "${SIM_RUNNER_ROOT}/lib/librunner.so"
    INTERFACE_INCLUDE_DIRECTORIES
        "${SIM_RUNNER_ROOT}/runner/sim_engine;${SIM_RUNNER_ROOT}/runner/common;${SIM_RUNNER_ROOT}/simlibs/include"
    INTERFACE_LINK_LIBRARIES "Boost::headers;Threads::Threads;toolkit::logkit;${CMAKE_DL_LIBS}"
)

include(GoogleTest)

add_library(late_reply_simlib MODULE late_reply_simlib.cpp)
target_include_directories(late_reply_simlib PRIVATE "${SIM_RUNNER_ROOT}/simlibs/include")
target_link_libraries(late_reply_simlib PRIVATE Boost::headers Threads::Threads)

add_executable(smoke_test_runner smoke_test.cpp)
add_dependencies(smoke_test_runner late_reply_simlib)
target_include_directories(smoke_test_runner PRIVATE "${SIM_RUNNER_ROOT}/runner/test")
target_compile_definitions(smoke_test_runner PRIVATE
    LATE_REPLY_SIMLIB_PATH="$<TARGET_FILE:late_reply_simlib>"
)
target_link_libraries(smoke_test_runner PRIVATE runner GTest::gtest_main)
set_target_properties(smoke_test_runner PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${SIM_RUNNER_OUTPUT_DIR}"
)

gtest_discover_tests(smoke_test_runner)

# Fault injection is confined to a test module loaded by the child.
add_library(worker_probe MODULE worker_probe.cpp)
target_include_directories(worker_probe PRIVATE "${SIM_RUNNER_ROOT}/simlibs/include")
target_link_libraries(worker_probe PRIVATE Boost::headers Threads::Threads)

add_executable(worker_regression_test worker_regression_test.cpp)
target_include_directories(worker_regression_test PRIVATE "${SIM_RUNNER_ROOT}/runner/test")
target_compile_definitions(worker_regression_test PRIVATE
    WORKER_PROBE_PATH="$<TARGET_FILE:worker_probe>"
)
add_dependencies(worker_regression_test worker_probe)
target_link_libraries(worker_regression_test PRIVATE runner GTest::gtest_main)
set_target_properties(worker_regression_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${SIM_RUNNER_OUTPUT_DIR}"
)
gtest_discover_tests(worker_regression_test PROPERTIES TIMEOUT 20 ENVIRONMENT "SIM_WORKER_WAIT_DEBUG=0")

# appDir() resolves /proc/self/exe. Use a separate directory so this test
# never renames, deletes or changes permissions on the real sim_worker.
add_executable(missing_worker_test missing_worker_test.cpp)
target_link_libraries(missing_worker_test PRIVATE runner GTest::gtest_main)
set_target_properties(missing_worker_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/without_worker"
)
gtest_discover_tests(missing_worker_test PROPERTIES TIMEOUT 10)
