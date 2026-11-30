CXX       := g++
CXXFLAGS  := -std=c++11 -Wall -Wextra -pedantic -O2 -Ithird_party -MMD -MP
LDFLAGS   := -pthread

BUILD_DIR := build
TARGETS   := $(BUILD_DIR)/daemon $(BUILD_DIR)/client
OBJS      := $(BUILD_DIR)/daemon.o $(BUILD_DIR)/client.o
DEPS      := $(OBJS:.o=.d)

.PHONY: all clean

all: $(TARGETS)

$(BUILD_DIR)/daemon: $(BUILD_DIR)/daemon.o | $(BUILD_DIR)
	$(CXX) $(LDFLAGS) $< -o $@

$(BUILD_DIR)/client: $(BUILD_DIR)/client.o | $(BUILD_DIR)
	$(CXX) $< -o $@

$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
