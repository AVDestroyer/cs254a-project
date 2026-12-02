SIMULATOR_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
PROJECT_ROOT := $(abspath $(SIMULATOR_DIR)/..)
ROOT_DIR := $(realpath ../../..)
include $(ROOT_DIR)/config.mk

ifndef VARIANT
$(error VARIANT must be single or batch)
endif

PROJECT := $(PROJECT_NAME)
QFT_DIR := $(PROJECT_ROOT)/algorithms/qft
SRC_DIR := $(QFT_DIR)/$(VARIANT)/gpu
SINGLE_GPU_DIR := $(QFT_DIR)/single/gpu
SRCS := $(SRC_DIR)/main.cpp
VX_SRCS := $(SINGLE_GPU_DIR)/kernel.cpp \
           $(SINGLE_GPU_DIR)/fused_kernel.cpp \
           $(SIMULATOR_DIR)/noise_kernel.cpp
ifeq ($(VARIANT),batch)
VX_SRCS += $(SRC_DIR)/batch_kernel.cpp
endif
HDRS := $(wildcard $(QFT_DIR)/single/cpu/*.h) \
        $(wildcard $(QFT_DIR)/batch/cpu/*.h) \
        $(wildcard $(QFT_DIR)/single/gpu/*.h) \
        $(wildcard $(SRC_DIR)/*.h) \
        $(SIMULATOR_DIR)/state.h $(SIMULATOR_DIR)/cpu_ops.h \
        $(SIMULATOR_DIR)/benchmark.h $(SIMULATOR_DIR)/vortex_runner.h \
        $(SIMULATOR_DIR)/gpu_tuning.h $(SIMULATOR_DIR)/noise.h \
        $(SIMULATOR_DIR)/noise_kernel.h
VX_HDRS := $(SINGLE_GPU_DIR)/common.h $(wildcard $(SRC_DIR)/*.h) \
           $(SIMULATOR_DIR)/state.h $(SIMULATOR_DIR)/noise_kernel.h
KERNEL_LIB := vortex2
OPTS ?= -n4

include $(ROOT_DIR)/tests/regression/common.mk

ifndef DEBUG
CXXFLAGS += -O3 -march=native
endif
