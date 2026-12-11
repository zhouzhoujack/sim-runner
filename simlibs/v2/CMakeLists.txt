add_library(simlib_v2 SHARED 
    simlib_v2.cpp
)

target_include_directories(simlib_v2 PRIVATE
    ${SIM_RUNNER_ROOT}/include
    ${SIM_RUNNER_ROOT}/runner/common
)
target_link_libraries(simlib_v2 PRIVATE 
    Boost::boost 
    toolkit::logkit
)

set_target_properties(simlib_v2 PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${SIM_RUNNER_ROOT}/sim-libs
)
