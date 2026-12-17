# Shortcuts for the CMake build in build/. Run `make help` for the list.

BUILD_DIR := build

.PHONY: all cocoon tests clean help

## all: build cocoon and the tests
all: $(BUILD_DIR)/CMakeCache.txt
	cmake --build $(BUILD_DIR) -j

## cocoon: build only the cocoon binary (build/cocoon)
cocoon: $(BUILD_DIR)/CMakeCache.txt
	cmake --build $(BUILD_DIR) -j --target cocoon

## tests: build only the tests (build/tests/cocoon_tests)
tests: $(BUILD_DIR)/CMakeCache.txt
	cmake --build $(BUILD_DIR) -j --target cocoon_tests

## clean: delete the compiled output, keeping the configured build and fetched deps
clean:
	@if [ -f $(BUILD_DIR)/CMakeCache.txt ]; then cmake --build $(BUILD_DIR) --target clean; fi

help:
	@sed -n 's/^## //p' $(MAKEFILE_LIST)

# configure once; cmake re-runs itself when a CMakeLists.txt changes
$(BUILD_DIR)/CMakeCache.txt:
	cmake -B $(BUILD_DIR)
