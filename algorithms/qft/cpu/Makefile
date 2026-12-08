PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build

CXX ?= g++
DEBUG ?=

BASE_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -I$(PROJECT_ROOT)
ifeq ($(filter 1 yes true,$(DEBUG)),)
	OPT_CXXFLAGS ?= -O3 -march=native -DNDEBUG
	OBJ_DIR := $(BUILD_DIR)/obj/cpu
	SHARED_OBJ_DIR := $(BUILD_DIR)/obj/tqsim
	TARGET := $(BUILD_DIR)/cpu_sim
else
	OPT_CXXFLAGS ?= -O0 -g3 -fno-omit-frame-pointer -DDEBUG
	OBJ_DIR := $(BUILD_DIR)/obj/cpu-debug
	SHARED_OBJ_DIR := $(BUILD_DIR)/obj/tqsim-debug
	TARGET := $(BUILD_DIR)/cpu_sim_debug
endif
CPU_CXXFLAGS ?= $(BASE_CXXFLAGS) $(OPT_CXXFLAGS)

QUBITS ?= 10
SHOTS ?= 1024
SIM_OPTS ?= -n$(QUBITS) -s$(SHOTS)

CPU_SRCS := main.cpp sim.cpp gate.cpp noise.cpp
SHARED_SRCS := tqsim/partition.cpp

CPU_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(CPU_SRCS))
SHARED_OBJS := $(patsubst $(PROJECT_ROOT)/tqsim/%.cpp,$(SHARED_OBJ_DIR)/%.o,$(addprefix $(PROJECT_ROOT)/,$(SHARED_SRCS)))
ALL_OBJS := $(CPU_OBJS) $(SHARED_OBJS)
ALL_DEPS := $(ALL_OBJS:.o=.d)

.PHONY: all debug run run-debug clean

all: $(TARGET)

debug:
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) \
		PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) \
		QUBITS=$(QUBITS) SHOTS=$(SHOTS) SIM_OPTS="$(SIM_OPTS)" \
		DEBUG=1 all

run: $(TARGET)
	$(TARGET) $(SIM_OPTS)

run-debug:
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) \
		PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) \
		QUBITS=$(QUBITS) SHOTS=$(SHOTS) SIM_OPTS="$(SIM_OPTS)" \
		DEBUG=1 run

$(TARGET): $(ALL_OBJS) | $(BUILD_DIR)
	$(CXX) $(CPU_CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.cpp | $(OBJ_DIR)
	$(CXX) $(CPU_CXXFLAGS) -MMD -MP -c $< -o $@

$(SHARED_OBJ_DIR)/%.o: $(PROJECT_ROOT)/tqsim/%.cpp | $(SHARED_OBJ_DIR)
	$(CXX) $(CPU_CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR) $(OBJ_DIR) $(SHARED_OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR)/cpu_sim $(BUILD_DIR)/cpu_sim_debug \
		$(BUILD_DIR)/obj/cpu $(BUILD_DIR)/obj/cpu-debug \
		$(BUILD_DIR)/obj/tqsim $(BUILD_DIR)/obj/tqsim-debug

-include $(ALL_DEPS)
