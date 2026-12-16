/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

#ifdef RAPIDFUZZ_SIMD

namespace rapidfuzz {
namespace detail {

/**
 * @brief bitvectors of strings with at most MaxLen (<= 64) characters, which are processed in groups of
 * native_simd<VecType>::size strings (VecType is selected based on MaxLen).
 *
 * The strings are packed back to back into the 64 bit words of a BlockPatternMatchVector, so one simd load
 * fetches the bitvectors of one string for every lane.
 */
template <int MaxLen>
struct MultiShortPatternStorage {
    static_assert(MaxLen <= 64, "expected MaxLen <= 64");

    RAPIDFUZZ_CONSTEXPR_CXX14 static size_t get_vec_size()
    {
#    ifdef RAPIDFUZZ_AVX2
        using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
        using namespace simd_neon;
#    else
        using namespace simd_sse2;
#    endif
        RAPIDFUZZ_IF_CONSTEXPR (MaxLen <= 8)
            return native_simd<uint8_t>::size;
        else RAPIDFUZZ_IF_CONSTEXPR (MaxLen <= 16)
            return native_simd<uint16_t>::size;
        else RAPIDFUZZ_IF_CONSTEXPR (MaxLen <= 32)
            return native_simd<uint32_t>::size;
        else
            return native_simd<uint64_t>::size;
    }

    static size_t find_block_count(size_t count)
    {
        size_t vec_size = get_vec_size();
        size_t simd_vec_count = ceil_div(count, vec_size);
        return ceil_div(simd_vec_count * vec_size * MaxLen, 64);
    }

    explicit MultiShortPatternStorage(size_t count)
        : input_count(count), pos(0), PM(find_block_count(count) * 64)
    {}

    /* number of results, which are written (multiple of the vector size) */
    size_t result_count() const
    {
        size_t vec_size = get_vec_size();
        return ceil_div(input_count, vec_size) * vec_size;
    }

    template <typename InputIt1>
    size_t insert(InputIt1 first1, InputIt1 last1)
    {
        auto len = std::distance(first1, last1);
        int block_pos = static_cast<int>((pos * MaxLen) % 64);
        auto block = (pos * MaxLen) / 64;
        assert(len <= MaxLen);

        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");

        for (; first1 != last1; ++first1) {
            PM.insert(block, *first1, block_pos);
            block_pos++;
        }
        return pos++;
    }

    size_t input_count;
    size_t pos;
    BlockPatternMatchVector PM;
};

} // namespace detail
} // namespace rapidfuzz

#endif /* RAPIDFUZZ_SIMD */
