cmake_minimum_required(VERSION 3.20)
project(LanguageEvolutionSimulator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(LANGSIM_BUILD_TESTS "Build unit tests" ON)
option(LANGSIM_BUILD_CLI "Build the langevolve CLI" ON)
option(LANGSIM_BUILD_BENCHMARKS "Build benchmarks" ON)

add_subdirectory(engine)

if(LANGSIM_BUILD_CLI)
  add_subdirectory(cli)
endif()

if(LANGSIM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(LANGSIM_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()
