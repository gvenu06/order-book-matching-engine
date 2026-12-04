cmake_minimum_required(VERSION 3.20)
project(order_book_matching_engine CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

include(FetchContent)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(googletest GIT_REPOSITORY https://github.com/google/googletest.git GIT_TAG v1.15.2)
FetchContent_Declare(benchmark GIT_REPOSITORY https://github.com/google/benchmark.git GIT_TAG v1.9.1)
FetchContent_MakeAvailable(googletest benchmark)

find_package(Threads REQUIRED)

add_library(ob INTERFACE)
target_include_directories(ob INTERFACE include)
target_link_libraries(ob INTERFACE Threads::Threads)

add_executable(ob_replay src/replay.cpp)
target_link_libraries(ob_replay PRIVATE ob)

add_executable(ob_bench bench/bench_engine.cpp)
target_link_libraries(ob_bench PRIVATE ob benchmark::benchmark_main)

add_executable(ob_latency bench/latency.cpp)
target_link_libraries(ob_latency PRIVATE ob)

enable_testing()
add_executable(ob_tests tests/test_order_book.cpp tests/test_protocol.cpp)
target_link_libraries(ob_tests PRIVATE ob GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(ob_tests)
