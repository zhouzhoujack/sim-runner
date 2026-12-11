include(CTest)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
add_subdirectory("${PROJECT_SOURCE_DIR}/simlibs" "${PROJECT_BINARY_DIR}/simlibs")
add_subdirectory("${PROJECT_SOURCE_DIR}/demo" "${PROJECT_BINARY_DIR}/demo")

add_executable(sim-runner "${PROJECT_SOURCE_DIR}/main.cpp")

target_include_directories(sim-runner PRIVATE
    "${PROJECT_SOURCE_DIR}/src/engine"
    "${PROJECT_SOURCE_DIR}/demo"
)

target_link_libraries(sim-runner PRIVATE
    sim_demo
    sim_engine
    common
    Threads::Threads
)