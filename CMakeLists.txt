cmake_minimum_required(VERSION 3.20)

project(order_book VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
FetchContent_Declare(btree
  GIT_REPOSITORY https://github.com/Kronuz/btree.git
  GIT_TAG        c642876701bfab8af52c4399418aedd35b64fa00)
FetchContent_MakeAvailable(btree)

add_library(ob INTERFACE)
target_include_directories(ob INTERFACE include)
target_compile_features(ob INTERFACE cxx_std_20)
target_link_libraries(ob INTERFACE btree::btree)

option(BUILD_TESTS "Build the tests" ON)
option(BUILD_BENCHMARKS "Build the benchmarks" ON)

if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(BUILD_BENCHMARKS)
  add_subdirectory(bench)
endif()