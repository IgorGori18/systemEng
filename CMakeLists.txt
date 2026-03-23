cmake_minimum_required(VERSION 3.13)

project(systempi_course)

include(CTest)

find_package(Catch2 REQUIRED)

add_subdirectory(tasks)
