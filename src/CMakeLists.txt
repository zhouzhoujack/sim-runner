cmake_minimum_required(VERSION 3.16)

project(sim-runner LANGUAGES CXX)

# Adapt to CMake 4.x policies: use <PACKAGE>_ROOT set by the toolchain; FindBoost uses config mode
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

include("/home/hz/toolchain/cmake/toolchain.cmake")

find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)
find_package(Threads REQUIRED)

# Boost 1.82 的 cstdfloat 会对 std::numeric_limits<__float128> 做特化，
# 与 GCC 15 的 libstdc++ 内置特化冲突（redefinition）。本项目不使用 __float128，
# 关闭 Boost 的 quadmath 支持以消除冲突。
add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_subdirectory(common)
add_subdirectory(engine)
add_subdirectory("${SIM_RUNNER_ROOT}/simlibs" "${CMAKE_BINARY_DIR}/simlibs")
add_subdirectory("${SIM_RUNNER_ROOT}/demo" "${CMAKE_BINARY_DIR}/demo")

add_executable(sim-runner "${SIM_RUNNER_ROOT}/main.cpp")

target_include_directories(sim-runner PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/engine"
    "${SIM_RUNNER_ROOT}/demo"
)

target_link_libraries(sim-runner PRIVATE
    sim_demo
    sim_engine
    common
    Threads::Threads
)