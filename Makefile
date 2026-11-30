CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra -Wpedantic
CUDA_NVCC ?= nvcc
CUDA_ARCH ?= native
CUDAFLAGS ?= -O3 -std=c++17 --fmad=false
BUILD_DIR ?= build
SOURCES = main.cpp build.cpp spool.cpp render.cpp
HEADERS = volume.hpp raycast.hpp spool.hpp

EXERCISE_SOURCES = exercise/workflow.cpp exercise/algorithms.cpp exercise/check_leaf.cpp
EXERCISE_HEADERS = exercise/workflow.hpp

.PHONY: all gpu exercise check-leaf
all: $(BUILD_DIR)/cfd-render

gpu: $(BUILD_DIR)/cfd-render-gpu

exercise: $(BUILD_DIR)/check-leaf

check-leaf: exercise
	"$(BUILD_DIR)/check-leaf"

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/cfd-render: $(SOURCES) $(HEADERS) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -ffp-contract=off $(SOURCES) $(LDFLAGS) $(LDLIBS) -o "$@"

$(BUILD_DIR)/cfd-render-gpu: $(SOURCES) $(HEADERS) gpu.cu gpu.hpp | $(BUILD_DIR)
	$(CUDA_NVCC) $(CPPFLAGS) $(CUDAFLAGS) -arch=$(CUDA_ARCH) -DCFD_CUDA \
		-Xcompiler=-ffp-contract=off $(SOURCES) gpu.cu $(LDFLAGS) $(LDLIBS) -o "$@"

$(BUILD_DIR)/check-leaf: $(EXERCISE_SOURCES) $(EXERCISE_HEADERS) | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(EXERCISE_SOURCES) $(LDFLAGS) $(LDLIBS) -o "$@"
