cmake_minimum_required(VERSION 3.25)

project(MiniCad VERSION 0.1.0 DESCRIPTION "A parametric 3D drawing application" LANGUAGES C CXX)

option(MINICAD_BUILD_APP "Build the desktop application" ON)
option(MINICAD_BUILD_TESTS "Build the unit tests" ON)
option(MINICAD_BUILD_SOLAR_DEMO "Build the solar system demo (needs MINICAD_BUILD_APP)" ON)
option(MINICAD_SOLAR_DOWNLOAD_TEXTURES "Download the planet textures for the solar system demo at configure time" ON)
option(MINICAD_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(MINICAD_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(cmake/CompilerOptions.cmake)
include(cmake/Dependencies.cmake)

add_subdirectory(src/core)

if(MINICAD_BUILD_APP)
  add_subdirectory(src/app)
endif()

add_subdirectory(demos/solar_system)

if(MINICAD_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
