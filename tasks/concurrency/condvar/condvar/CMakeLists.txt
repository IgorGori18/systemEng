add_library(condvar INTERFACE)

target_include_directories(condvar INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_executable(condvar_tests
    tests/unit.cpp
    tests/stress.cpp
)

target_link_libraries(condvar_tests
    condvar
    Catch2::Catch2WithMain
)


add_test(NAME condvar_tests COMMAND condvar_tests)