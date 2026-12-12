.DEFAULT_GOAL := all

PROJECT_ROOT ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
GPU_DIR := $(PROJECT_ROOT)/algorithms/qft/gpu
BUILD_DIR ?= $(PROJECT_ROOT)/build

VORTEX_HOME ?= $(PROJECT_ROOT)/third_party/vortex
VORTEX_BUILD := $(VORTEX_HOME)/build
VORTEX_APP_DIR := $(VORTEX_BUILD)/tests/regression/qft_gpu
VORTEX_MAKEFILE := $(abspath $(lastword $(MAKEFILE_LIST)))
VORTEX_CONFIGS ?= -DVX_CFG_NUM_CORES=16 -DVX_CFG_L2_ENABLE -DVX_CFG_EXT_TCU_ENABLE -DVX_CFG_TCU_SPARSE_ENABLE

TARGET := $(BUILD_DIR)/gpu_sim
KERNEL_BIN := $(BUILD_DIR)/kernel.vxbin

ifeq ($(VORTEX_SUBMAKE),1)

ROOT_DIR := $(realpath ../../..)
include $(ROOT_DIR)/config.mk

PROJECT := qft_gpu
KERNEL_LIB := vortex2

SRCS := $(GPU_DIR)/main.cpp \
    $(GPU_DIR)/sim.cpp \
    $(PROJECT_ROOT)/algorithms/qft/cpu/gate.cpp \
    $(PROJECT_ROOT)/algorithms/qft/cpu/noise.cpp \
    $(PROJECT_ROOT)/shared/qasm_loader.cpp \
    $(PROJECT_ROOT)/shared/fusion.cpp \
    $(PROJECT_ROOT)/shared/quantum_types.cpp \
    $(PROJECT_ROOT)/tqsim/subcircuit.cpp

VX_SRCS := $(GPU_DIR)/gate_kernel.cpp $(GPU_DIR)/unitary_tcu_kernel.cpp \
    $(GPU_DIR)/unitary_tcu_sparse_kernel.cpp

HDRS := $(wildcard $(GPU_DIR)/*.h) \
    $(PROJECT_ROOT)/shared/quantum_types.h \
    $(PROJECT_ROOT)/shared/gate_types.h \
    $(PROJECT_ROOT)/shared/qasm_loader.h \
    $(PROJECT_ROOT)/algorithms/qft/cpu/gate.h \
    $(PROJECT_ROOT)/algorithms/qft/cpu/noise.h \
    $(PROJECT_ROOT)/tqsim/subcircuit.h

VX_HDRS := $(GPU_DIR)/common.h \
    $(PROJECT_ROOT)/shared/quantum_types.h

CXXFLAGS += -std=c++17 -O3 -I$(PROJECT_ROOT)
VX_CFLAGS += -I$(PROJECT_ROOT)

LDFLAGS += -Wl,-rpath,$(VORTEX_BUILD)/sw/runtime
include $(ROOT_DIR)/tests/regression/common.mk

else

.PHONY: all debug clean check-vortex

all: check-vortex
	@mkdir -p $(BUILD_DIR) $(VORTEX_APP_DIR)
	$(MAKE) -C $(VORTEX_APP_DIR) -f $(VORTEX_MAKEFILE) \
        VORTEX_SUBMAKE=1 \
        CONFIGS='$(VORTEX_CONFIGS)' \
        PROJECT_ROOT=$(PROJECT_ROOT) \
        BUILD_DIR=$(BUILD_DIR) \
        PROJECT=qft_gpu \
        APP=$(TARGET) \
        all
	cp $(VORTEX_APP_DIR)/kernel.vxbin $(KERNEL_BIN)

debug: check-vortex
	@mkdir -p $(BUILD_DIR) $(VORTEX_APP_DIR)
	$(MAKE) -C $(VORTEX_APP_DIR) -f $(VORTEX_MAKEFILE) \
        VORTEX_SUBMAKE=1 \
        CONFIGS='$(VORTEX_CONFIGS)' \
        PROJECT_ROOT=$(PROJECT_ROOT) \
        BUILD_DIR=$(BUILD_DIR) \
        PROJECT=qft_gpu \
        APP=$(TARGET) \
        DEBUG=1 \
        all
	cp $(VORTEX_APP_DIR)/kernel.vxbin $(KERNEL_BIN)

check-vortex:
	@test -f $(VORTEX_BUILD)/config.mk || \
        (echo "Vortex is not configured; run scripts/setup-vortex.sh first"; exit 1)
	@mkdir -p $(PROJECT_ROOT)/.cache/ccache
	@CCACHE_DIR=$(PROJECT_ROOT)/.cache/ccache $(MAKE) -s -C $(VORTEX_BUILD)/sw/runtime/simx \
        CONFIGS='$(VORTEX_CONFIGS)'

clean:
	@mkdir -p $(VORTEX_APP_DIR)
	$(MAKE) -C $(VORTEX_APP_DIR) -f $(VORTEX_MAKEFILE) \
        VORTEX_SUBMAKE=1 \
        PROJECT_ROOT=$(PROJECT_ROOT) \
        BUILD_DIR=$(BUILD_DIR) \
        PROJECT=qft_gpu \
        APP=$(TARGET) \
        clean
	$(RM) $(TARGET) $(KERNEL_BIN)

endif
