cmake_minimum_required(VERSION 3.22)
project(ow2ds VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# One runtime for every target: the DLL must not depend on the VC++
# redistributable, and the tests link the same static library the DLL does.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Sources are globbed per directory so parallel branches that each add files
# never conflict in this file.
file(GLOB OW2DS_CORE_SOURCES CONFIGURE_DEPENDS core/src/*.cpp)
add_library(ow2ds_core STATIC ${OW2DS_CORE_SOURCES})
target_include_directories(ow2ds_core PUBLIC core/include)

if(WIN32 AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/win/CMakeLists.txt)
  add_subdirectory(win)
endif()

# Unit tests run on the build machine, so a cross build skips them.
if(NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  file(GLOB OW2DS_TEST_SOURCES CONFIGURE_DEPENDS core/tests/*.cpp)
  add_executable(ow2ds_tests ${OW2DS_TEST_SOURCES})
  target_include_directories(ow2ds_tests PRIVATE third_party/doctest)
  target_link_libraries(ow2ds_tests PRIVATE ow2ds_core)
  if(MSVC)
    # Tests read a temp directory from the environment; MSVC flags plain getenv as deprecated.
    target_compile_definitions(ow2ds_tests PRIVATE _CRT_SECURE_NO_WARNINGS)
  endif()
  # test_settings checks docs/install.md against the settings table.
  target_compile_definitions(ow2ds_tests PRIVATE OW2DS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME ow2ds_tests COMMAND ow2ds_tests)
endif()
