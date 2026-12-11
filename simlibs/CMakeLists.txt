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

include("/home/hz/toolchain/cmake/toolchain.cmake")
find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)

add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)

add_subdirectory(v1)
add_subdirectory(v2)