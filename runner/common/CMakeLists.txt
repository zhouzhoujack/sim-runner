
add_library(common STATIC
    ipc_msg_queue.cpp
    ipc_shm.cpp
)
set_target_properties(common PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SIM_RUNNER_ROOT}/simlibs/include
)

target_link_libraries(common PUBLIC
    toolkit::logkit
    Boost::headers
)
