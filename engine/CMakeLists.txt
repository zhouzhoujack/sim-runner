add_subdirectory(sim_engine)
add_subdirectory(worker)

if(BUILD_TESTING)
	add_subdirectory(test)
endif()