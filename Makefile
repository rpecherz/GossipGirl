CXX       ?= g++
SANITIZER ?= none
WERROR    ?= 0

BUILD_ROOT := build
WARN_FLAGS := -Wall -Wextra -pedantic
ifeq ($(WERROR),1)
WARN_FLAGS += -Werror
endif

ifeq ($(filter-out none,$(SANITIZER)),)
BUILD_DIR := $(BUILD_ROOT)
OPT_FLAGS := -O2
SAN_FLAGS :=
else ifeq ($(SANITIZER),asan)
BUILD_DIR := $(BUILD_ROOT)/asan
OPT_FLAGS := -O1 -g -fno-omit-frame-pointer
SAN_FLAGS := -fsanitize=address,undefined -fno-sanitize-recover=all
else ifeq ($(SANITIZER),tsan)
BUILD_DIR := $(BUILD_ROOT)/tsan
OPT_FLAGS := -O1 -g -fno-omit-frame-pointer
SAN_FLAGS := -fsanitize=thread
else
$(error Unknown SANITIZER='$(SANITIZER)'. Supported values: none, asan, tsan)
endif

INCLUDES := -Icommon -Iapi -Idaemon -isystem third_party
CXXFLAGS := -std=c++11 $(WARN_FLAGS) $(OPT_FLAGS) $(SAN_FLAGS) -MMD -MP $(INCLUDES)
LDFLAGS  := -pthread $(SAN_FLAGS)

rwildcard = $(sort $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(if $(filter $(subst *,%,$2),$(notdir $d)),$d)))

COMMON_SRCS     := $(call rwildcard,common,*.cpp)
API_SRCS        := $(call rwildcard,api,*.cpp)
DAEMON_SRCS     := $(call rwildcard,daemon,*.cpp)
DAEMON_LIB_SRCS := $(filter-out daemon/daemon.cpp,$(DAEMON_SRCS))
EXAMPLE_SRCS    := $(call rwildcard,examples,*.cpp)
UNIT_TEST_SRCS  := $(call rwildcard,tests/unit,*.cpp)
INT_TEST_SRCS   := $(call rwildcard,tests/integration,test_*.cpp)

COMMON_OBJS     := $(COMMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
API_OBJS        := $(API_SRCS:%.cpp=$(BUILD_DIR)/%.o)
DAEMON_OBJS     := $(DAEMON_SRCS:%.cpp=$(BUILD_DIR)/%.o)
DAEMON_LIB_OBJS := $(DAEMON_LIB_SRCS:%.cpp=$(BUILD_DIR)/%.o)
EXAMPLE_OBJS    := $(EXAMPLE_SRCS:%.cpp=$(BUILD_DIR)/%.o)
UNIT_TEST_OBJS  := $(UNIT_TEST_SRCS:%.cpp=$(BUILD_DIR)/%.o)
INT_TEST_OBJS   := $(INT_TEST_SRCS:%.cpp=$(BUILD_DIR)/%.o)

DAEMON_BIN    := $(BUILD_DIR)/bin/daemon
EXAMPLE_BINS  := $(patsubst examples/%.cpp,$(BUILD_DIR)/bin/%,$(EXAMPLE_SRCS))
UNIT_TEST_BIN := $(BUILD_DIR)/tests/unit_tests
INT_TEST_BINS := $(patsubst tests/integration/%.cpp,$(BUILD_DIR)/tests/integration/%,$(INT_TEST_SRCS))

ALL_OBJS := $(COMMON_OBJS) $(API_OBJS) $(DAEMON_OBJS) $(EXAMPLE_OBJS) $(UNIT_TEST_OBJS) $(INT_TEST_OBJS)
DEPS     := $(ALL_OBJS:.o=.d)

CPPCHECK_FLAGS := --enable=warning,performance,portability \
                  --std=c++11 \
                  --error-exitcode=1 \
                  --suppress=missingIncludeSystem \
                  -D'NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(...)=' \
                  -I common -I api -I daemon

.PHONY: all test test-unit test-integration lint clean

all: $(DAEMON_BIN) $(EXAMPLE_BINS)

$(DAEMON_BIN): $(DAEMON_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(EXAMPLE_BINS): $(BUILD_DIR)/bin/%: $(BUILD_DIR)/examples/%.o $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(UNIT_TEST_BIN): $(UNIT_TEST_OBJS) $(DAEMON_LIB_OBJS) $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(INT_TEST_BINS): $(BUILD_DIR)/tests/integration/%: $(BUILD_DIR)/tests/integration/%.o $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test-unit: $(UNIT_TEST_BIN)
	@./$(UNIT_TEST_BIN)

test-integration: all $(INT_TEST_BINS)
	@set -e; \
	for bin in $(INT_TEST_BINS); do \
		BIN_DIR="$(BUILD_DIR)/bin" ./$$bin; \
	done

test: test-unit test-integration

lint:
	cppcheck $(CPPCHECK_FLAGS) api common daemon examples

clean:
	rm -rf $(BUILD_ROOT)

-include $(DEPS)
