add_library(sim_demo STATIC
    task_common.cpp
    task_0.cpp
    task_1.cpp
    task_2.cpp
)

target_include_directories(sim_demo PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(sim_demo PUBLIC
    sim_engine
    common
)

add_executable(sim-runner main.cpp)
target_link_libraries(sim-runner PRIVATE sim_demo Threads::Threads)
add_dependencies(sim-runner sim_worker simlib_v1 simlib_v2)
