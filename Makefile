CXX ?= g++

# Build configuration:
#   SANITIZER=none|asan|tsan   (default: none)
#   WERROR=0|1                 (default: 0)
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
CXXFLAGS := -std=c++11 $(WARN_FLAGS) $(OPT_FLAGS) $(SAN_FLAGS) -MMD -MP $(INCLUDES) $(EXTRA_CXXFLAGS)
LDFLAGS  := -pthread $(SAN_FLAGS) $(EXTRA_LDFLAGS)

# Optional framework flags for tests (configured when adding a unit test framework)
TEST_CXXFLAGS ?=
TEST_LDFLAGS  ?=

# Recursive wildcard helper matching filenames (supports nested subdirectories on future branches)
rwildcard = $(sort $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(if $(filter $(subst *,%,$2),$(notdir $d)),$d)))

# Auto-discovered project sources
COMMON_SRCS  := $(call rwildcard,common,*.cpp)
API_SRCS     := $(call rwildcard,api,*.cpp)
DAEMON_SRCS  := $(call rwildcard,daemon,*.cpp)
EXAMPLE_SRCS := $(call rwildcard,examples,*.cpp)

# Keep daemon entry point separate from reusable daemon modules so unit tests can link daemon logic
DAEMON_MAIN_SRC := $(or $(wildcard daemon/main.cpp),$(wildcard daemon/daemon.cpp))
DAEMON_LIB_SRCS := $(filter-out $(DAEMON_MAIN_SRC),$(DAEMON_SRCS))

# Auto-discovered test sources
UNIT_TEST_SRCS   := $(call rwildcard,tests/unit,*.cpp)
INT_TEST_SRCS    := $(call rwildcard,tests/integration,test_*.cpp)
INT_TEST_SCRIPTS := $(call rwildcard,tests/integration,test_*.sh)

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

ifneq ($(UNIT_TEST_SRCS),)
UNIT_TEST_TARGET := $(UNIT_TEST_BIN)
endif

ALL_OBJS := $(COMMON_OBJS) $(API_OBJS) $(DAEMON_OBJS) $(EXAMPLE_OBJS) $(UNIT_TEST_OBJS) $(INT_TEST_OBJS)
DEPS     := $(ALL_OBJS:.o=.d)

# Static analysis configuration (scans project code; excludes third_party and doctest macro-heavy tests)
CPPCHECK       ?= cppcheck
LINT_DIRS      := $(wildcard api common daemon examples)
CPPCHECK_FLAGS := --enable=warning,performance,portability \
                  --std=c++11 \
                  --error-exitcode=1 \
                  --inline-suppr \
                  --suppress=missingIncludeSystem \
                  --suppress='*:third_party/*' \
                  -i third_party \
                  -I common -I api -I daemon

.PHONY: all test test-unit test-integration lint clean

all: $(DAEMON_BIN) $(EXAMPLE_BINS)

$(DAEMON_BIN): $(DAEMON_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)

ifneq ($(EXAMPLE_BINS),)
$(EXAMPLE_BINS): $(BUILD_DIR)/bin/%: $(BUILD_DIR)/examples/%.o $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS)
endif

$(UNIT_TEST_BIN): $(UNIT_TEST_OBJS) $(DAEMON_LIB_OBJS) $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS) $(TEST_LDFLAGS)

ifneq ($(INT_TEST_BINS),)
$(INT_TEST_BINS): $(BUILD_DIR)/tests/integration/%: $(BUILD_DIR)/tests/integration/%.o $(API_OBJS) $(COMMON_OBJS)
	@mkdir -p $(@D)
	$(CXX) $^ -o $@ $(LDFLAGS) $(TEST_LDFLAGS)
endif

ifneq ($(UNIT_TEST_OBJS)$(INT_TEST_OBJS),)
$(UNIT_TEST_OBJS) $(INT_TEST_OBJS): CXXFLAGS += $(TEST_CXXFLAGS)
endif

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test-unit: $(UNIT_TEST_TARGET)
	@if [ -n "$(UNIT_TEST_TARGET)" ]; then \
		echo "=== Running $(UNIT_TEST_TARGET) ==="; \
		BIN_DIR="$(BUILD_DIR)/bin" ./$(UNIT_TEST_TARGET); \
	else \
		echo "No unit tests found in tests/unit/"; \
	fi

test-integration: all $(INT_TEST_BINS)
	@set -e; \
	if [ -n "$(INT_TEST_BINS)" ]; then \
		for bin in $(INT_TEST_BINS); do \
			echo "=== Running $$bin ==="; \
			BIN_DIR="$(BUILD_DIR)/bin" ./$$bin; \
		done; \
	fi; \
	if [ -n "$(INT_TEST_SCRIPTS)" ]; then \
		for script in $(INT_TEST_SCRIPTS); do \
			echo "=== Running $$script ==="; \
			BIN_DIR="$(BUILD_DIR)/bin" bash "$$script"; \
		done; \
	fi

test: test-unit test-integration
	@if [ -z "$(UNIT_TEST_SRCS)$(INT_TEST_SRCS)$(INT_TEST_SCRIPTS)" ]; then \
		echo "ERROR: No tests found under tests/unit/ or tests/integration/" >&2; \
		exit 1; \
	fi

lint:
	$(CPPCHECK) $(CPPCHECK_FLAGS) $(LINT_DIRS)

clean:
	rm -rf $(BUILD_ROOT)

-include $(DEPS)
