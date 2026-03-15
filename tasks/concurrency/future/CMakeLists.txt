add_library(futures INTERFACE)

target_include_directories(futures INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_executable(futures_tests
    tests/unit.cpp
)

target_link_libraries(futures_tests
    futures
    Catch2::Catch2WithMain
)

add_test(NAME futures_tests COMMAND futures_tests)