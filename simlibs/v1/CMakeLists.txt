
add_library(simlib_v1 SHARED 
    simlib_v1.cpp
)

target_include_directories(simlib_v1 PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src/common
)

target_link_libraries(simlib_v1 PRIVATE 
    Boost::boost 
    toolkit::logkit
)

set_target_properties(simlib_v1 PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/libs
)
