cmake_minimum_required(VERSION 3.16)
project(cocoon VERSION 0.1.0 LANGUAGES CXX)

# Generate build/compile_commands.json for clangd and clang-tidy
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COCOON_BUILD_TESTS "Build unit tests" ON)

include(FetchContent)
FetchContent_Declare(
  cxxopts
  GIT_REPOSITORY https://github.com/jarro2783/cxxopts.git
  GIT_TAG        v3.2.1
)
FetchContent_MakeAvailable(cxxopts)

# Everything except main.cpp, shared by the binary and the tests.
add_library(cocoon_core INTERFACE)
target_include_directories(cocoon_core INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(cocoon_core INTERFACE cxxopts::cxxopts)
target_compile_options(cocoon_core INTERFACE -Wall -Wextra -Wpedantic)

add_executable(cocoon src/main.cpp)
target_link_libraries(cocoon PRIVATE cocoon_core)

if(COCOON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
