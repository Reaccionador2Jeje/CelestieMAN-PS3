CXX ?= c++
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O2 -Wall -Wextra -pedantic
CXXFLAGS += -std=c++11
BUILD_DIR := build
RUNTIME_SOURCE := source/runtime/linux_runtime.cpp
DESKTOP_SOURCE := source/desktop/desktop.cpp
HOST_SOURCES := source/core/config.cpp source/library/game_library.cpp source/packages/manifest.cpp source/packages/catalog.cpp source/packages/package_manager.cpp source/shell/command_shell.cpp $(RUNTIME_SOURCE) $(DESKTOP_SOURCE) source/main.cpp
HOST_OBJECTS := $(patsubst source/%.cpp,$(BUILD_DIR)/host/%.o,$(HOST_SOURCES))
UI_SOURCES := source/core/config.cpp source/library/game_library.cpp source/packages/manifest.cpp source/packages/catalog.cpp source/packages/package_manager.cpp source/remote/remote_client.cpp $(RUNTIME_SOURCE) $(DESKTOP_SOURCE) source/ui/ui.cpp source/ui/main_ui.cpp
UI_OBJECTS := $(patsubst source/%.cpp,$(BUILD_DIR)/ui/%.o,$(UI_SOURCES))

.PHONY: all host ui remote-test runtime-test desktop-test ps3 ps3-pkg clean
all: host
host: $(BUILD_DIR)/celestieman
ui: $(BUILD_DIR)/celestieman-ui

remote-test: $(BUILD_DIR)/remote-client-test
	./$(BUILD_DIR)/remote-client-test
runtime-test: $(BUILD_DIR)/linux-runtime-test
	./$(BUILD_DIR)/linux-runtime-test
desktop-test: $(BUILD_DIR)/desktop-test
	./$(BUILD_DIR)/desktop-test

$(BUILD_DIR)/linux-runtime-test: $(RUNTIME_SOURCE) tests/linux_runtime_test.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/desktop-test: $(RUNTIME_SOURCE) $(DESKTOP_SOURCE) source/library/game_library.cpp source/core/config.cpp tests/desktop_test.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/remote-client-test: source/remote/remote_client.cpp tests/remote_client_test.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/celestieman-ui: $(UI_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/celestieman: $(HOST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/host/%.o: source/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(BUILD_DIR)/ui/%.o: source/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

ps3:
	@test -n "$(PS3DEV)" || (echo "PS3DEV is not set"; exit 1)
	@test -n "$(PSL1GHT)" || (echo "PSL1GHT is not set"; exit 1)
	$(MAKE) -C ps3

ps3-pkg:
	@test -n "$(PS3DEV)" || (echo "PS3DEV is not set"; exit 1)
	@test -n "$(PSL1GHT)" || (echo "PSL1GHT is not set"; exit 1)
	$(MAKE) -C ps3 pkg
clean:
	rm -rf $(BUILD_DIR)
