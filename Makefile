.DEFAULT_GOAL := qft-single-cpu

PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
QFT_DIR := $(PROJECT_ROOT)/algorithms/qft
SIMULATOR_DIR := $(PROJECT_ROOT)/simulator
VORTEX_BUILD := $(PROJECT_ROOT)/third_party/vortex/build
VORTEX_MK := $(SIMULATOR_DIR)/vortex.mk

CPU_CXXFLAGS ?= -std=c++17 -O3 -march=native -Wall -Wextra -Wpedantic
export CCACHE_DIR := $(PROJECT_ROOT)/.cache/ccache
export POCL_CACHE_DIR := $(PROJECT_ROOT)/.cache/pocl

QFT_QUBITS ?= 10
QFT_BLOCK ?=
QFT_WORK ?=
QFT_SUBMISSION ?= individual
QFT_FUSED ?= 0
QFT_BATCH_SIZE ?= 4
QFT_BATCH_METHOD ?= serial
NOISE_OPTS ?=

QFT_SINGLE_OPTS = -n$(QFT_QUBITS) $(if $(QFT_BLOCK),-b$(QFT_BLOCK)) \
	$(if $(QFT_WORK),-w$(QFT_WORK)) -s$(QFT_SUBMISSION) \
	$(if $(filter 1 yes true,$(QFT_FUSED)),--fused) $(NOISE_OPTS)
QFT_BATCH_OPTS = -n$(QFT_QUBITS) -B$(QFT_BATCH_SIZE) -m$(QFT_BATCH_METHOD) \
	$(if $(QFT_BLOCK),-b$(QFT_BLOCK)) $(if $(QFT_WORK),-w$(QFT_WORK)) \
	-s$(QFT_SUBMISSION)

PERF ?= 1
VORTEX_DEBUG ?=
VORTEX_CORES ?= 16
VORTEX_WARPS ?= 4
VORTEX_THREADS ?= 4
VORTEX_CONFIGS = -DVX_CFG_NUM_CORES=$(VORTEX_CORES) \
	-DVX_CFG_NUM_WARPS=$(VORTEX_WARPS) \
	-DVX_CFG_NUM_THREADS=$(VORTEX_THREADS) \
	-DVX_CFG_L2_ENABLE $(CONFIGS)

QFT_SINGLE_CPU_BINARY := $(PROJECT_ROOT)/build/qft-single-cpu
QFT_BATCH_CPU_BINARY := $(PROJECT_ROOT)/build/qft-batch-cpu

.PHONY: qft-single-cpu qft-single-cpu-run qft-batch-cpu qft-batch-cpu-run \
	qft-single-build qft-single-simx qft-single-rtlsim \
	qft-batch-build qft-batch-simx qft-batch-rtlsim \
	qft-batch-serial-simx qft-batch-manual-simx qft-batch-ell-simx \
	qft-build qft-simx qft-rtlsim qft-cpu qft-cpu-run check-vortex

$(QFT_SINGLE_CPU_BINARY): $(QFT_DIR)/single/cpu/main.cpp $(QFT_DIR)/single/cpu/reference.h \
	$(SIMULATOR_DIR)/state.h $(SIMULATOR_DIR)/cpu_ops.h $(SIMULATOR_DIR)/benchmark.h Makefile
	mkdir -p $(dir $@)
	$(CXX) $(CPU_CXXFLAGS) $< -o $@

$(QFT_BATCH_CPU_BINARY): $(QFT_DIR)/batch/cpu/main.cpp $(QFT_DIR)/batch/cpu/reference.h \
	$(QFT_DIR)/single/cpu/reference.h $(SIMULATOR_DIR)/benchmark.h Makefile
	mkdir -p $(dir $@)
	$(CXX) $(CPU_CXXFLAGS) $< -o $@

qft-single-cpu: $(QFT_SINGLE_CPU_BINARY)
qft-single-cpu-run: qft-single-cpu
	$(QFT_SINGLE_CPU_BINARY) $(QFT_QUBITS)
qft-batch-cpu: $(QFT_BATCH_CPU_BINARY)
qft-batch-cpu-run: qft-batch-cpu
	$(QFT_BATCH_CPU_BINARY) $(QFT_QUBITS) $(QFT_BATCH_SIZE)

check-vortex:
	@mkdir -p $(CCACHE_DIR) $(POCL_CACHE_DIR)
	@test -f $(VORTEX_BUILD)/config.mk || \
		(echo "Vortex is not configured; run scripts/setup-vortex.sh first"; exit 1)

qft-single-build qft-single-simx qft-single-rtlsim: VARIANT = single
qft-single-build qft-single-simx qft-single-rtlsim: PROJECT_NAME = qft_single
qft-single-build qft-single-simx qft-single-rtlsim: ALGORITHM_OPTS = $(QFT_SINGLE_OPTS)
qft-batch-build qft-batch-simx qft-batch-rtlsim: VARIANT = batch
qft-batch-build qft-batch-simx qft-batch-rtlsim: PROJECT_NAME = qft_batch
qft-batch-build qft-batch-simx qft-batch-rtlsim: ALGORITHM_OPTS = $(QFT_BATCH_OPTS)

qft-single-build qft-batch-build: VORTEX_TARGET = all
qft-single-simx qft-batch-simx: VORTEX_TARGET = run-simx
qft-single-rtlsim qft-batch-rtlsim: VORTEX_TARGET = run-rtlsim

qft-single-build qft-single-simx qft-single-rtlsim \
qft-batch-build qft-batch-simx qft-batch-rtlsim: check-vortex
	mkdir -p $(VORTEX_BUILD)/tests/regression/$(PROJECT_NAME)
	$(MAKE) -C $(VORTEX_BUILD)/tests/regression/$(PROJECT_NAME) -f $(VORTEX_MK) \
		VARIANT=$(VARIANT) PROJECT_NAME=$(PROJECT_NAME) OPTS="$(ALGORITHM_OPTS)" \
		PERF=$(PERF) DEBUG=$(VORTEX_DEBUG) CONFIGS="$(VORTEX_CONFIGS)" $(VORTEX_TARGET)

# Preserve the pre-batching QFT commands used by earlier reports.
qft-build: qft-single-build
qft-simx: qft-single-simx
qft-rtlsim: qft-single-rtlsim
qft-cpu: qft-single-cpu
qft-cpu-run: qft-single-cpu-run

qft-batch-serial-simx: QFT_BATCH_METHOD = serial
qft-batch-manual-simx: QFT_BATCH_METHOD = manual
qft-batch-ell-simx: QFT_BATCH_METHOD = ell
qft-batch-serial-simx qft-batch-manual-simx qft-batch-ell-simx: qft-batch-simx
