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

    static constexpr size_t get_vec_size()
    {
#    ifdef RAPIDFUZZ_AVX2
        using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
        using namespace simd_neon;
#    else
        using namespace simd_sse2;
#    endif
        return MaxLen <= 8    ? static_cast<size_t>(native_simd<uint8_t>::size)
               : MaxLen <= 16 ? static_cast<size_t>(native_simd<uint16_t>::size)
               : MaxLen <= 32 ? static_cast<size_t>(native_simd<uint32_t>::size)
                              : static_cast<size_t>(native_simd<uint64_t>::size);
    }

    static size_t find_block_count(size_t count)
    {
        size_t vec_size = get_vec_size();
        size_t simd_vec_count = ceil_div(count, vec_size);
        return ceil_div(checked_mul(simd_vec_count, vec_size, MaxLen), 64);
    }

    explicit MultiShortPatternStorage(size_t count)
        : input_count(count), pos(0), PM(checked_mul(find_block_count(count), 64))
    {}

    /* number of results, which are written (multiple of the vector size) */
    static constexpr size_t result_count(size_t count)
    {
        return ceil_div(count, get_vec_size()) * get_vec_size();
    }

    size_t result_count() const
    {
        return result_count(input_count);
    }

    template <typename InputIt1>
    size_t insert(InputIt1 first1, InputIt1 last1)
    {
        size_t len = static_cast<size_t>(std::distance(first1, last1));
        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");
        if (len > static_cast<size_t>(MaxLen)) throw std::invalid_argument("string longer than max_len");

        int block_pos = static_cast<int>((pos * MaxLen) % 64);
        auto block = (pos * MaxLen) / 64;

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

/**
 * @brief bitvectors of arbitrary long strings, which are processed in groups of native_simd<uint64_t>::size
 * strings (4 with AVX2, 2 with SSE2) using the blockwise algorithm.
 *
 * The bitvectors of a group are interleaved: for every character the 64 bit words of all strings of the
 * group are stored next to each other for each block of 64 characters. So one simd load fetches the
 * bitvectors of one block of all strings in the group. This is fastest when the strings are of similar
 * length, since every group needs as many blocks as its longest string.
 */
struct MultiLongPatternStorage {
    static constexpr size_t get_lanes()
    {
#    ifdef RAPIDFUZZ_AVX2
        return simd_avx2::native_simd<uint64_t>::size;
#    elif defined(RAPIDFUZZ_NEON)
        return simd_neon::native_simd<uint64_t>::size;
#    else
        return simd_sse2::native_simd<uint64_t>::size;
#    endif
    }

    /**
     * @param count number of strings, that are going to be inserted
     * @param longest_len length of the longest string, that is going to be inserted
     */
    MultiLongPatternStorage(size_t count, size_t longest_len)
        : input_count(count),
          pos(0),
          block_stride(std::max<size_t>(1, ceil_div(longest_len, 64))),
          PM(checked_mul(ceil_div(count, get_lanes()), block_stride, get_lanes(), 64)),
          group_blocks(ceil_div(count, get_lanes()), 0)
    {
        str_lens.resize(result_count());
    }

    /* number of results, which are written (multiple of the lanes) */
    static constexpr size_t result_count(size_t count)
    {
        return ceil_div(count, get_lanes()) * get_lanes();
    }

    size_t result_count() const
    {
        return result_count(input_count);
    }

    template <typename InputIt1>
    void insert(InputIt1 first1, InputIt1 last1)
    {
        size_t len = static_cast<size_t>(std::distance(first1, last1));
        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");
        if (len > block_stride * 64) throw std::invalid_argument("string longer than max_len");

        size_t group = pos / get_lanes();
        size_t lane = pos % get_lanes();
        str_lens[pos] = len;
        group_blocks[group] = std::max(group_blocks[group], ceil_div(len, 64));

        size_t i = 0;
        for (; first1 != last1; ++first1, ++i) {
            size_t word = (group * block_stride + i / 64) * get_lanes() + lane;
            PM.insert(word, *first1, static_cast<int>(i % 64));
        }
        pos++;
    }

    /**
     * @brief calls kernel(group_scores, PM, word_offset, words, lens1) for every group of strings. The
     * 64 bit word of block b and lane j of a group is word `word_offset + b * lanes + j` of PM.
     */
    template <typename Kernel>
    void for_each_group(size_t* scores, size_t score_count, Kernel kernel) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        constexpr size_t lanes = get_lanes();
        for (size_t group = 0; group < group_blocks.size(); ++group)
            kernel(scores + group * lanes, PM, group * block_stride * lanes, group_blocks[group],
                   &str_lens[group * lanes]);
    }

    size_t input_count;
    size_t pos;
    /* blocks per group in PM */
    size_t block_stride;
    BlockPatternMatchVector PM;
    /* blocks used by the longest string of each group */
    std::vector<size_t> group_blocks;
    std::vector<size_t> str_lens;
};

} // namespace detail
} // namespace rapidfuzz

#endif /* RAPIDFUZZ_SIMD */
