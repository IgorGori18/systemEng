project(semaphore LANGUAGES CXX)

add_library(semaphore INTERFACE)

target_include_directories(semaphore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)


add_executable(semaphore_tests
    tests/unit.cpp
)

target_link_libraries(semaphore_tests
    semaphore
    Catch2::Catch2WithMain
)

add_test(NAME semaphore_tests COMMAND semaphore_tests)