PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build

VORTEX_BUILD := $(PROJECT_ROOT)/third_party/vortex/build
VORTEX_MK := $(PROJECT_ROOT)/algorithms/qft/gpu/vortex.mk

export CCACHE_DIR ?= $(PROJECT_ROOT)/.cache/ccache
export POCL_CACHE_DIR ?= $(PROJECT_ROOT)/.cache/pocl

QUBITS ?= 10
SHOTS ?= 1024
SIM_OPTS ?= -n$(QUBITS) -s$(SHOTS)

PERF ?= 1
VORTEX_DEBUG ?=
VORTEX_CORES ?= 16
VORTEX_WARPS ?= 4
VORTEX_THREADS ?= 4
VORTEX_CONFIGS ?= -DVX_CFG_NUM_CORES=$(VORTEX_CORES) \
	-DVX_CFG_NUM_WARPS=$(VORTEX_WARPS) \
	-DVX_CFG_NUM_THREADS=$(VORTEX_THREADS) \
	-DVX_CFG_L2_ENABLE $(CONFIGS)

ifneq ($(filter 1 yes true,$(VORTEX_DEBUG)),)
	PROJECT_NAME := gpu_sim_debug
	VORTEX_DEBUG_FLAG := 1
else
	PROJECT_NAME := gpu_sim
	VORTEX_DEBUG_FLAG :=
endif
VORTEX_REGRESSION_DIR := $(VORTEX_BUILD)/tests/regression/$(PROJECT_NAME)

GPU_SRCS := $(addprefix $(PROJECT_ROOT)/algorithms/qft/gpu/,main.cpp sim.cpp gate.cpp noise.cpp) \
	$(PROJECT_ROOT)/tqsim/partition.cpp

.PHONY: all debug simx simx-debug rtlsim rtlsim-debug check-vortex clean

check-vortex:
	@mkdir -p $(CCACHE_DIR) $(POCL_CACHE_DIR)
	@test -f $(VORTEX_BUILD)/config.mk || \
		(echo "Vortex is not configured; run scripts/setup-vortex.sh first"; exit 1)

all: VORTEX_TARGET = all
simx: VORTEX_TARGET = run-simx
rtlsim: VORTEX_TARGET = run-rtlsim

all simx rtlsim: check-vortex | $(BUILD_DIR)
	mkdir -p $(VORTEX_REGRESSION_DIR)
	$(MAKE) -C $(VORTEX_REGRESSION_DIR) -f $(VORTEX_MK) \
		PROJECT_ROOT=$(PROJECT_ROOT) \
		PROJECT_NAME=$(PROJECT_NAME) \
		SRCS="$(GPU_SRCS)" \
		OUT_DIR=$(BUILD_DIR) \
		OPTS="$(SIM_OPTS)" \
		PERF=$(PERF) DEBUG=$(VORTEX_DEBUG_FLAG) CONFIGS="$(VORTEX_CONFIGS)" $(VORTEX_TARGET)

debug:
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) \
		PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) \
		QUBITS=$(QUBITS) SHOTS=$(SHOTS) SIM_OPTS="$(SIM_OPTS)" \
		PERF=$(PERF) VORTEX_DEBUG=1 VORTEX_CONFIGS="$(VORTEX_CONFIGS)" all

simx-debug:
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) \
		PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) \
		QUBITS=$(QUBITS) SHOTS=$(SHOTS) SIM_OPTS="$(SIM_OPTS)" \
		PERF=$(PERF) VORTEX_DEBUG=1 VORTEX_CONFIGS="$(VORTEX_CONFIGS)" simx

rtlsim-debug:
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) \
		PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) \
		QUBITS=$(QUBITS) SHOTS=$(SHOTS) SIM_OPTS="$(SIM_OPTS)" \
		PERF=$(PERF) VORTEX_DEBUG=1 VORTEX_CONFIGS="$(VORTEX_CONFIGS)" rtlsim

clean:
	rm -rf $(BUILD_DIR)/gpu_sim $(BUILD_DIR)/gpu_sim_debug \
		$(VORTEX_BUILD)/tests/regression/gpu_sim \
		$(VORTEX_BUILD)/tests/regression/gpu_sim_debug
