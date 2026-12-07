
/* SPDX-License-Identifier: MIT */
/* Copyright © 2022 Max Bachmann */
#pragma once

/* RAPIDFUZZ_LTO_HACK is used to differentiate functions between different
 * translation units to avoid warnings when using lto */
#ifndef RAPIDFUZZ_EXCLUDE_SIMD
#    if __AVX2__
#        define RAPIDFUZZ_SIMD
#        define RAPIDFUZZ_AVX2
#        define RAPIDFUZZ_LTO_HACK 0
#        include <rapidfuzz/details/simd_avx2.hpp>

#    elif (defined(_M_AMD64) || defined(_M_X64)) || defined(__SSE2__)
#        define RAPIDFUZZ_SIMD
#        define RAPIDFUZZ_SSE2
#        define RAPIDFUZZ_LTO_HACK 1
#        include <rapidfuzz/details/simd_sse2.hpp>

/* NEON is part of the AArch64 base architecture. The vector code reinterprets
 * 64 bit words as smaller lanes, so it is only enabled for little endian.
 * MSVC defines _M_ARM64 instead; Windows on Arm is always little endian */
#    elif (defined(__aarch64__) && defined(__ARM_NEON) && !defined(__AARCH64EB__)) || defined(_M_ARM64)
#        define RAPIDFUZZ_SIMD
#        define RAPIDFUZZ_NEON
#        define RAPIDFUZZ_LTO_HACK 2
#        include <rapidfuzz/details/simd_neon.hpp>
#    endif
#endif