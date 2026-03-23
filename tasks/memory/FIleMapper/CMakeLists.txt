cmake_minimum_required(VERSION 3.13)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(sort_data sort_data.cpp)
add_executable(generate_data generate_data.cpp)
add_executable(check_sorted check_sorted.cpp)
