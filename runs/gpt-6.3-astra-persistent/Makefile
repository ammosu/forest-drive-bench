CXX := g++
CXXFLAGS := -std=c++20 -O3 -ffp-contract=off -fopenmp -pthread -Wall -Wextra -Wno-missing-field-initializers -Isrc -MMD -MP
LDLIBS := -fopenmp -lvulkan -lpng -pthread
SOURCES := $(wildcard src/*.cpp)
OBJECTS := $(patsubst src/%.cpp,build/%.o,$(SOURCES))
SHADERS := $(patsubst shaders/%.comp,build/%.spv,$(wildcard shaders/*.comp))
.PHONY: all
all: build/larch $(SHADERS)
build/larch: $(OBJECTS)
	$(CXX) $^ $(LDLIBS) -o $@
build/%.o: src/%.cpp | build
	TMPDIR="$(CURDIR)/build" $(CXX) $(CXXFLAGS) -c $< -o $@
build/%.spv: shaders/%.comp $(wildcard shaders/*.glsl) src/materials.h | build
	glslc --target-env=vulkan1.2 -Ishaders -Isrc -O $< -o $@
build:
	mkdir -p build
-include $(OBJECTS:.o=.d)
build/clearance: checks/clearance.cpp $(filter-out build/main.o,$(OBJECTS))
	TMPDIR="$(CURDIR)/build" $(CXX) $(CXXFLAGS) $^ -fopenmp -o $@
build/telemetry: checks/telemetry.cpp $(filter-out build/main.o,$(OBJECTS))
	TMPDIR="$(CURDIR)/build" $(CXX) $(CXXFLAGS) $^ -fopenmp -o $@
.PHONY: check motion
motion: build/telemetry
	build/telemetry >build/drive.csv
	python3 checks/motion.py build/drive.csv
check: build/clearance motion
	build/clearance
