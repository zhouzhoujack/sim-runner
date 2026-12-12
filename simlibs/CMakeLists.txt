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
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
get_filename_component(SIM_RUNNER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SIMLIB_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(SIMLIB_0_1_0_PUBLIC_DIR "${SIM_RUNNER_ROOT}/sim-libs/0.1.0")
set(SIMLIB_0_2_0_PUBLIC_DIR "${SIM_RUNNER_ROOT}/sim-libs/0.2.0")

include("/home/hz/toolchain/cmake/toolchain.cmake")
find_package(Boost REQUIRED COMPONENTS filesystem system)
find_package(toolkit REQUIRED COMPONENTS logkit)

add_compile_definitions(BOOST_CSTDFLOAT_NO_LIBQUADMATH_SUPPORT)

add_custom_target(publish_simlib_0_1_0_headers ALL
	COMMAND ${CMAKE_COMMAND} -E make_directory "${SIMLIB_0_1_0_PUBLIC_DIR}/include"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${SIMLIB_INCLUDE_DIR}" "${SIMLIB_0_1_0_PUBLIC_DIR}/include"
)

add_custom_target(publish_simlib_0_2_0_headers ALL
	COMMAND ${CMAKE_COMMAND} -E make_directory "${SIMLIB_0_2_0_PUBLIC_DIR}/include"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${SIMLIB_INCLUDE_DIR}" "${SIMLIB_0_2_0_PUBLIC_DIR}/include"
)

add_library(simlib_0_1_0 SHARED src/simlib_0_1_0.cpp)
target_include_directories(simlib_0_1_0 PRIVATE ${SIMLIB_INCLUDE_DIR})
target_link_libraries(simlib_0_1_0 PRIVATE Boost::boost toolkit::logkit)
add_dependencies(simlib_0_1_0 publish_simlib_0_1_0_headers)
set_target_properties(simlib_0_1_0 PROPERTIES
	LIBRARY_OUTPUT_DIRECTORY ${SIMLIB_0_1_0_PUBLIC_DIR}/lib
	OUTPUT_NAME simlib
	VERSION 0.1.0
	SOVERSION 0
)

add_library(simlib_0_2_0 SHARED src/simlib_0_2_0.cpp)
target_include_directories(simlib_0_2_0 PRIVATE ${SIMLIB_INCLUDE_DIR})
target_link_libraries(simlib_0_2_0 PRIVATE Boost::boost toolkit::logkit)
add_dependencies(simlib_0_2_0 publish_simlib_0_2_0_headers)
set_target_properties(simlib_0_2_0 PROPERTIES
	LIBRARY_OUTPUT_DIRECTORY ${SIMLIB_0_2_0_PUBLIC_DIR}/lib
	OUTPUT_NAME simlib
	VERSION 0.2.0
	SOVERSION 0
)