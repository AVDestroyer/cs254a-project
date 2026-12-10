PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build

CXX ?= g++
CXXFLAGS ?= -std=c++17 -O3 -I$(PROJECT_ROOT)
DEBUGFLAGS ?= -std=c++17 -O0 -g3 -I$(PROJECT_ROOT)

SRCS := $(PROJECT_ROOT)/algorithms/qft/gpu/main.cpp \
	$(PROJECT_ROOT)/algorithms/qft/gpu/sim.cpp \
	$(PROJECT_ROOT)/algorithms/qft/gpu/gate.cpp \
	$(PROJECT_ROOT)/algorithms/qft/gpu/noise.cpp \
	$(PROJECT_ROOT)/algorithms/qft/shared/quantum_types.cpp \
	$(PROJECT_ROOT)/tqsim/subcircuit.cpp

TARGET := $(BUILD_DIR)/gpu_sim
DEBUG_TARGET := $(BUILD_DIR)/gpu_sim_debug

.PHONY: all debug clean

all: $(TARGET)

debug: $(DEBUG_TARGET)

$(TARGET): $(SRCS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(DEBUG_TARGET): $(SRCS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(DEBUGFLAGS) $^ -o $@

clean:
	rm -f $(TARGET) $(DEBUG_TARGET)
