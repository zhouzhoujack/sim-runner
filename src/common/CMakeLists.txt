
add_library(common STATIC
    ipc_msg_queue.cpp
    ipc_shm.cpp
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(common PUBLIC
    toolkit::logkit
    Boost::headers
)
