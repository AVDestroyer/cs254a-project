PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build

VORTEX_BUILD := $(PROJECT_ROOT)/third_party/vortex/build
VORTEX_MK := $(PROJECT_ROOT)/algorithms/qft/gpu/vortex.mk
VORTEX_REGRESSION_DIR := $(VORTEX_BUILD)/tests/regression/quantum_sim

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

GPU_SRCS := $(addprefix $(PROJECT_ROOT)/algorithms/qft/gpu/,main.cpp sim.cpp gate.cpp noise.cpp) \
	$(PROJECT_ROOT)/tqsim/partition.cpp

.PHONY: all simx rtlsim check-vortex clean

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
		PROJECT_NAME=gpu_sim \
		SRCS="$(GPU_SRCS)" \
		OUT_DIR=$(BUILD_DIR) \
		OPTS="$(SIM_OPTS)" \
		PERF=$(PERF) DEBUG=$(VORTEX_DEBUG) CONFIGS="$(VORTEX_CONFIGS)" $(VORTEX_TARGET)

clean:
	rm -rf $(BUILD_DIR)/gpu_sim $(VORTEX_REGRESSION_DIR)
