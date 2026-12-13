#!/bin/bash
# Build renderer, shader and post tool.
set -e
cd "$(dirname "$0")"
mkdir -p build frames out/progress
glslc --target-env=vulkan1.3 -O src/pt.comp -o build/pt.spv
g++ -O2 -march=native -fopenmp -std=c++17 -Wno-unused-result src/main.cpp -o build/render -lvulkan &
g++ -O3 -march=native -fopenmp -std=c++17 -Wno-unused-result src/post.cpp -o build/post &
g++ -O2 -std=c++17 src/audio.cpp -o build/audio &
wait
echo build ok
