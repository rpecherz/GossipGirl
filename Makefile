CXX       := g++
CXXFLAGS  := -std=c++11 -Wall -Wextra -pedantic -O2 -MMD -MP -Icommon -Iapi -Ithird_party
LDFLAGS   := -pthread

BUILD_DIR := build

COMMON_SRCS := common/socket_utils.cpp common/message.cpp common/config.cpp common/frame.cpp
DAEMON_SRCS := daemon/daemon.cpp daemon/client_handler.cpp daemon/client_registry.cpp daemon/server.cpp
CLIENT_SRCS := examples/test_client.cpp
API_SRCS    := api/client.cpp
PING_SRCS := examples/ping_client.cpp

COMMON_OBJS := $(COMMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
DAEMON_OBJS := $(DAEMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
CLIENT_OBJS := $(CLIENT_SRCS:%.cpp=$(BUILD_DIR)/%.o)
API_OBJS    := $(API_SRCS:%.cpp=$(BUILD_DIR)/%.o)
PING_OBJS   := $(PING_SRCS:%.cpp=$(BUILD_DIR)/%.o)


DEPS := $(COMMON_OBJS:.o=.d) $(DAEMON_OBJS:.o=.d) $(CLIENT_OBJS:.o=.d) $(API_OBJS:.o=.d) $(PING_OBJS:.o=.d)

.PHONY: all clean

all: $(BUILD_DIR)/bin/daemon $(BUILD_DIR)/bin/test_client $(BUILD_DIR)/bin/ping_client

$(BUILD_DIR)/bin/daemon: $(DAEMON_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/bin/test_client: $(CLIENT_OBJS) $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/bin/ping_client: $(PING_OBJS) $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)