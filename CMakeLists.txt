cmake_minimum_required(VERSION 3.16)
project(rayforge CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_executable(rayforge src/main.cpp)
target_include_directories(rayforge PRIVATE include)
target_compile_options(rayforge PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(rayforge PRIVATE Threads::Threads)

enable_testing()
add_executable(test_rayforge tests/test_rayforge.cpp)
target_include_directories(test_rayforge PRIVATE include)
target_compile_options(test_rayforge PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(test_rayforge PRIVATE Threads::Threads)
add_test(NAME rayforge_tests COMMAND test_rayforge)
