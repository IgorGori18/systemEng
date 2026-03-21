cmake_minimum_required(VERSION 3.13)

project(mycpu_fuse LANGUAGES CXX)

include(GNUInstallDirs)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CTest)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (BUILD_TESTING AND NOT TARGET Catch2::Catch2 AND NOT TARGET Catch2::Catch2WithMain)
  find_package(Catch2 REQUIRED)
endif()

add_library(mycpu_device STATIC
    src/device.cpp
)
target_include_directories(mycpu_device PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if (BUILD_TESTING)
  if (TARGET Catch2::Catch2WithMain)
    add_executable(fuse_unit_tests tests/unit.cpp)
    target_link_libraries(fuse_unit_tests PRIVATE mycpu_device Catch2::Catch2WithMain)
  else()
    add_executable(fuse_unit_tests tests/unit.cpp)
    target_link_libraries(fuse_unit_tests PRIVATE mycpu_device Catch2::Catch2Main Catch2::Catch2)
  endif()
  add_test(NAME fuse_unit_tests COMMAND fuse_unit_tests)
endif()

find_package(PkgConfig QUIET)
if (PkgConfig_FOUND)
  pkg_check_modules(FUSE3 QUIET fuse3>=3.2)
endif()

if (FUSE3_FOUND)
  add_executable(mycpufs src/main.cpp)
  target_include_directories(mycpufs PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${FUSE3_INCLUDE_DIRS}
  )
  target_link_directories(mycpufs PRIVATE ${FUSE3_LIBRARY_DIRS})
  target_link_libraries(mycpufs PRIVATE mycpu_device ${FUSE3_LIBRARIES})
  target_compile_options(mycpufs PRIVATE ${FUSE3_CFLAGS_OTHER})

  install(TARGETS mycpufs
      RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )

  add_test(NAME fuse_tree_integration
      COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/integration/tree-test.sh $<TARGET_FILE:mycpufs>
  )
  add_test(NAME fuse_device_integration
      COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/integration/device-test.sh $<TARGET_FILE:mycpufs>
  )
else()
  message(STATUS "fuse3>=3.2 not found: mycpufs target and integration tests are skipped")
endif()

find_package(Doxygen QUIET)
if (DOXYGEN_FOUND)
  set(DOXYGEN_PROJECT_NAME "mycpu-fuse")
  set(DOXYGEN_PROJECT_BRIEF "FUSE CPU emulator")
  set(DOXYGEN_GENERATE_LATEX NO)
  set(DOXYGEN_QUIET YES)
  set(DOXYGEN_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/docs)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in
                 ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY)

  add_custom_target(fuse-docs
      COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      COMMENT "Generate doxygen docs for mycpu-fuse"
      VERBATIM
  )
endif()

set(CPACK_PACKAGE_NAME "mycpu-fuse")
set(CPACK_PACKAGE_VENDOR "system-engineering-course")
set(CPACK_PACKAGE_VERSION "1.0.0")
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-${CMAKE_SYSTEM_NAME}")
set(CPACK_GENERATOR "TGZ;ZIP")
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CPack)
endif()
