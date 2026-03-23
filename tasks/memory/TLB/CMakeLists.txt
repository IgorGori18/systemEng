cmake_minimum_required(VERSION 3.13)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(tlb_bench tlb_bench.cpp)

if (NOT MSVC)
  target_compile_options(tlb_bench PRIVATE -O3)
endif()
