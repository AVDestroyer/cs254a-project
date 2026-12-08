PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build
OBJ_DIR := $(BUILD_DIR)/obj/cpu

CXX ?= g++
CPU_CXXFLAGS ?= -std=c++17 -O3 -march=native -Wall -Wextra -Wpedantic -I$(PROJECT_ROOT)

QUBITS ?= 10
SHOTS ?= 1024
SIM_OPTS ?= -n$(QUBITS) -s$(SHOTS)

CPU_SRCS := main.cpp sim.cpp gate.cpp noise.cpp
SHARED_SRCS := tqsim/partition.cpp

CPU_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(CPU_SRCS))
SHARED_OBJS := $(patsubst %.cpp,$(BUILD_DIR)/obj/%.o,$(SHARED_SRCS))
ALL_OBJS := $(CPU_OBJS) $(SHARED_OBJS)
ALL_DEPS := $(ALL_OBJS:.o=.d)

TARGET := $(BUILD_DIR)/cpu_sim

.PHONY: all run clean

all: $(TARGET)

run: $(TARGET)
	$(TARGET) $(SIM_OPTS)

$(TARGET): $(ALL_OBJS) | $(BUILD_DIR)
	$(CXX) $(CPU_CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.cpp | $(OBJ_DIR)
	$(CXX) $(CPU_CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/obj/tqsim/%.o: $(PROJECT_ROOT)/tqsim/%.cpp | $(BUILD_DIR)/obj/tqsim
	$(CXX) $(CPU_CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR) $(OBJ_DIR) $(BUILD_DIR)/obj/tqsim:
	mkdir -p $@

clean:
	rm -rf $(TARGET) $(OBJ_DIR) $(BUILD_DIR)/obj/tqsim

-include $(ALL_DEPS)
