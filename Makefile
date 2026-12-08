PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
BUILD_DIR := $(PROJECT_ROOT)/build

CPU_DIR := $(PROJECT_ROOT)/algorithms/qft/cpu
GPU_DIR := $(PROJECT_ROOT)/algorithms/qft/gpu

.PHONY: cpu gpu cpu-debug gpu-debug clean

cpu:
	$(MAKE) -C $(CPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) all

gpu:
	$(MAKE) -C $(GPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) all

cpu-debug:
	$(MAKE) -C $(CPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) debug

gpu-debug:
	$(MAKE) -C $(GPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) debug

clean:
	$(MAKE) -C $(CPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) clean
	$(MAKE) -C $(GPU_DIR) PROJECT_ROOT=$(PROJECT_ROOT) BUILD_DIR=$(BUILD_DIR) clean
	rm -rf $(BUILD_DIR)
