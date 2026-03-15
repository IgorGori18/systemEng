cmake_minimum_required(VERSION 3.13)

project(systempi_course)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Catch2 REQUIRED)

enable_testing()

add_subdirectory(tasks)