
add_executable(sim_worker
    sim_worker.cpp
    main.cpp
)

target_include_directories(sim_worker PRIVATE
    ${SIM_RUNNER_ROOT}/simlibs/include
)

target_link_libraries(sim_worker PRIVATE
    common
    Boost::headers
    Threads::Threads
    ${CMAKE_DL_LIBS}
)
