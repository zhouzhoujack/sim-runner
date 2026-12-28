cmake_minimum_required(VERSION 3.16)

project(demo LANGUAGES CXX)

if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
get_filename_component(SIM_RUNNER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
if(NOT DEFINED SIM_RUNNER_OUTPUT_DIR)
    set(SIM_RUNNER_OUTPUT_DIR "${SIM_RUNNER_ROOT}/build" CACHE PATH "Demo runtime output directory")
endif()

include("/home/hz/toolchain/cmake/toolchain.cmake")
find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)
find_package(Threads REQUIRED)

add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${SIM_RUNNER_OUTPUT_DIR}")

add_library(runner SHARED IMPORTED GLOBAL)
set_target_properties(runner PROPERTIES
    IMPORTED_LOCATION "${SIM_RUNNER_ROOT}/lib/librunner.so"
    INTERFACE_INCLUDE_DIRECTORIES
        "${SIM_RUNNER_ROOT}/runner/engine/sim_engine;${SIM_RUNNER_ROOT}/runner/common;${SIM_RUNNER_ROOT}/simlibs/include"
    INTERFACE_LINK_LIBRARIES "Boost::headers;Threads::Threads;toolkit::logkit;${CMAKE_DL_LIBS}"
)

add_library(sim_demo STATIC
    task_common.cpp
    tasks.cpp
)

target_include_directories(sim_demo PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(sim_demo PUBLIC
    runner
)

add_executable(sim_runner main.cpp)

target_link_libraries(sim_runner PRIVATE sim_demo 
    Threads::Threads
)
