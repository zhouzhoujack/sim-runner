
add_library(sim_engine STATIC 
    sim_engine.cpp
    simlib_handle.cpp
    simlib_manager.cpp
    simulator.cpp
)

target_include_directories(sim_engine PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR} 
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(sim_engine PUBLIC 
    common
    Boost::headers 
    Threads::Threads 
    ${CMAKE_DL_LIBS}
)
