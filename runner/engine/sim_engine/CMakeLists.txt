
add_library(runner SHARED
    sim_engine.cpp
    simlib_handle.cpp
    simlib_manager.cpp
    simulator.cpp
)

target_include_directories(runner PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} 
    ${SIM_RUNNER_ROOT}/simlibs/include
)

target_link_libraries(runner PUBLIC
    common
    Boost::headers 
    Threads::Threads 
    ${CMAKE_DL_LIBS}
)

set_target_properties(runner PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${SIM_RUNNER_ROOT}/lib
)
