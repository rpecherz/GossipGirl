CXX       := g++
CXXFLAGS  := -std=c++11 -Wall -Wextra -pedantic -O2 -MMD -MP -Icommon -Iapi -Ithird_party
LDFLAGS   := -pthread

BUILD_DIR := build

<<<<<<< HEAD
COMMON_SRCS := common/socket_utils.cpp
=======
COMMON_SRCS := common/socket_utils.cpp common/message.cpp
>>>>>>> f3905c1 (Refactored everything, 5 files, changed makefile and fixed includes accordingly)
DAEMON_SRCS := daemon/daemon.cpp
CLIENT_SRCS := examples/client.cpp

COMMON_OBJS := $(COMMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
DAEMON_OBJS := $(DAEMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
CLIENT_OBJS := $(CLIENT_SRCS:%.cpp=$(BUILD_DIR)/%.o)

DEPS := $(COMMON_OBJS:.o=.d) $(DAEMON_OBJS:.o=.d) $(CLIENT_OBJS:.o=.d)

.PHONY: all clean

all: $(BUILD_DIR)/bin/daemon $(BUILD_DIR)/bin/client

$(BUILD_DIR)/bin/daemon: $(DAEMON_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/bin/client: $(CLIENT_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)