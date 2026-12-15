FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential clang libclang-rt-18-dev cmake ninja-build git ca-certificates gdb \
    && rm -rf /var/lib/apt/lists/*

RUN git clone --depth 1 --branch v2.13.10 https://github.com/catchorg/Catch2.git /opt/Catch2

WORKDIR /src
COPY . /src

# One sanitized (ASan/UBSan) tree with the tests and the libFuzzer harnesses.
# The harnesses compare the optimised code against rapidfuzz_reference; run e.g.
#   ./build/fuzzing/fuzz_levenshtein_distance -max_total_time=60
# The full test suite is slow, run it with: ctest --test-dir build --output-on-failure
ENV CXX=clang++
RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
        -DRAPIDFUZZ_BUILD_TESTING=ON \
        -DRAPIDFUZZ_BUILD_FUZZERS=ON \
        -DFETCHCONTENT_SOURCE_DIR_CATCH2=/opt/Catch2 \
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
        -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
    && cmake --build build

RUN ctest --test-dir build -R Hamming --output-on-failure || echo "WARNING: smoke test failed"
