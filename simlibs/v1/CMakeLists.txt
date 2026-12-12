
add_library(simlib_v1 SHARED 
    simlib_v1.cpp
)

target_include_directories(simlib_v1 PRIVATE
    ${SIMLIB_INCLUDE_DIR}
    ${SIM_RUNNER_ROOT}/runner/common
)

target_link_libraries(simlib_v1 PRIVATE 
    Boost::boost 
    toolkit::logkit
)

add_dependencies(simlib_v1 publish_simlib_headers)

set_target_properties(simlib_v1 PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${SIM_RUNNER_ROOT}/sim-libs/lib
)
