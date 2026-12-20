cmake_minimum_required(VERSION 3.16)
project(cocoon VERSION 0.1.0 LANGUAGES CXX)

# Generate build/compile_commands.json for clangd and clang-tidy
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COCOON_BUILD_TESTS "Build unit tests" ON)

include(FetchContent)
FetchContent_Declare(
  CLI11
  GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
  GIT_TAG        v2.6.2
)
FetchContent_MakeAvailable(CLI11)

# Everything except main.cpp, shared by the binary and the tests.
add_library(cocoon_core STATIC src/cli.cpp src/child_stack.cpp src/container.cpp src/rootfs.cpp
  src/cgroup.cpp)
target_include_directories(cocoon_core PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(cocoon_core PRIVATE CLI11::CLI11)
target_compile_options(cocoon_core PUBLIC -Wall -Wextra -Wpedantic)

add_executable(cocoon src/main.cpp)
target_link_libraries(cocoon PRIVATE cocoon_core)

# API docs: cmake --build build --target docs, then open build/html/index.html
find_package(Doxygen)
if(DOXYGEN_FOUND)
  set(DOXYGEN_PROJECT_BRIEF "Lightweight Linux container runtime")
  set(DOXYGEN_USE_MDFILE_AS_MAINPAGE README.md)
  set(DOXYGEN_JAVADOC_AUTOBRIEF YES)
  set(DOXYGEN_EXTRACT_ALL YES)
  set(DOXYGEN_EXCLUDE_SYMBOLS "detail")
  doxygen_add_docs(docs README.md include src COMMENT "Generating API docs")
endif()

if(COCOON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
