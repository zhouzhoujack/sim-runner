find_package(GTest REQUIRED)

include(GoogleTest)

add_executable(sim_engine_test 
    sim_engine_test.cpp 
    pattern_transfer_test.cpp 
    input_validation_test.cpp
)
target_link_libraries(sim_engine_test PRIVATE runner GTest::gtest_main)

gtest_discover_tests(sim_engine_test)