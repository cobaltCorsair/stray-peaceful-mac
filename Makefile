CXX := xcrun clang++
APP ?= $(HOME)/Library/Application Support/Steam/steamapps/common/Stray/Stray.app
BIN := $(APP)/Contents/MacOS/Stray-Mac-Shipping
BUILD_DIR := build
DYLIB := $(BUILD_DIR)/StrayPeaceful.dylib
PROBE := $(BUILD_DIR)/symbol_probe
LAUNCHER := $(BUILD_DIR)/stray-peaceful-launcher

CXXFLAGS := -std=c++20 -arch arm64 -mmacosx-version-min=12.0 -Wall -Wextra -Wpedantic
DYLIB_FLAGS := -dynamiclib -fvisibility=hidden

.PHONY: all clean check probe

all: $(DYLIB) $(PROBE) $(LAUNCHER)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(DYLIB): src/StrayPeaceful.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(DYLIB_FLAGS) $< -o $@
	codesign --force --sign - $@

$(PROBE): tools/symbol_probe.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@

$(LAUNCHER): tools/launcher.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@
	codesign --force --sign - $@

check: all
	$(PROBE) "$(BIN)"

probe: $(PROBE)
	$(PROBE) "$(BIN)"

clean:
	rm -f "$(DYLIB)" "$(PROBE)" "$(LAUNCHER)"
