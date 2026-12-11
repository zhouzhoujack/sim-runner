cmake_minimum_required(VERSION 3.16)

project(sim-runner LANGUAGES CXX)

# Adapt to CMake 4.x policies: use <PACKAGE>_ROOT set by the toolchain; FindBoost uses config mode
if(POLICY CMP0144)
  cmake_policy(SET CMP0144 NEW)
endif()
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

add_subdirectory(src)
