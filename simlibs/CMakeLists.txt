cmake_minimum_required(VERSION 3.16)

project(simlibs LANGUAGES CXX)

if(POLICY CMP0144)
	cmake_policy(SET CMP0144 NEW)
endif()
if(POLICY CMP0167)
	cmake_policy(SET CMP0167 NEW)
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(SIM_RUNNER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SIMLIB_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(SIMLIB_PUBLIC_INCLUDE_DIR "${SIM_RUNNER_ROOT}/sim-libs/include")

include("/home/hz/toolchain/cmake/toolchain.cmake")
find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)

add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)

add_custom_target(publish_simlib_headers ALL
	COMMAND ${CMAKE_COMMAND} -E make_directory "${SIMLIB_PUBLIC_INCLUDE_DIR}"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${SIMLIB_INCLUDE_DIR}" "${SIMLIB_PUBLIC_INCLUDE_DIR}"
)

add_subdirectory(v1)
add_subdirectory(v2)