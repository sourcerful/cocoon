FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        v1.15.2
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(cocoon_tests
  error_test.cpp
  fd_test.cpp
  scope_guard_test.cpp
  config_test.cpp
  cli_test.cpp
  child_stack_test.cpp
  container_test.cpp
  cgroup_test.cpp
)
target_link_libraries(cocoon_tests PRIVATE cocoon_core GTest::gtest_main)
# Alpine rootfs from scripts/setup_rootfs.sh, used by the container tests
target_compile_definitions(cocoon_tests PRIVATE COCOON_ROOTFS_DIR="${PROJECT_SOURCE_DIR}/rootfs")

include(GoogleTest)
gtest_discover_tests(cocoon_tests)
