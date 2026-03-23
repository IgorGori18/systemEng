project(concurrency_mutex LANGUAGES CXX)

if (TARGET Catch2::Catch2WithMain)
  add_executable(mutex_unit_tests tests/unit.cpp)
  target_link_libraries(mutex_unit_tests PRIVATE Catch2::Catch2WithMain)
else()
  add_executable(mutex_unit_tests
      tests/catch_entry.cpp
      tests/unit.cpp
  )
  target_link_libraries(mutex_unit_tests PRIVATE Catch2::Catch2)
endif()

target_include_directories(mutex_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(mutex_unit_tests PRIVATE cxx_std_20)

if (BUILD_TESTING)
  add_test(NAME mutex_unit_tests COMMAND mutex_unit_tests)
endif()
