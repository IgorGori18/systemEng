add_library(mutex INTERFACE)

target_include_directories(mutex INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_executable(mutex_tests
    tests/unit.cpp
)

target_link_libraries(mutex_tests
    mutex
    Catch2::Catch2WithMain
)

add_test(NAME mutex_tests COMMAND mutex_tests)