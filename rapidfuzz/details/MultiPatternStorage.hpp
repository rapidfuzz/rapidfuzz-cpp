/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"

#include <algorithm>
#include <stdexcept>
#include <type_traits>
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
    static_assert(MaxLen >= 0 && MaxLen <= 64, "expected 0 <= MaxLen <= 64");

    using VecType = typename std::conditional<
        MaxLen <= 8, uint8_t,
        typename std::conditional<MaxLen <= 16, uint16_t,
                                  typename std::conditional<MaxLen <= 32, uint32_t, uint64_t>::type>::type>::
        type;

    static constexpr size_t lane_bits = sizeof(VecType) * 8;

    static constexpr size_t get_vec_size()
    {
#    ifdef RAPIDFUZZ_AVX2
        using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
        using namespace simd_neon;
#    else
        using namespace simd_sse2;
#    endif
        return static_cast<size_t>(native_simd<VecType>::size);
    }

    static size_t find_block_count(size_t count)
    {
        size_t vec_size = get_vec_size();
        size_t simd_vec_count = ceil_div(count, vec_size);
        return ceil_div(checked_mul(simd_vec_count, vec_size, lane_bits), 64);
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
    size_t insert(const Range<InputIt1>& s1)
    {
        size_t len = s1.size();
        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");
        if (len > static_cast<size_t>(MaxLen)) throw std::invalid_argument("string longer than max_len");

        int block_pos = static_cast<int>((pos * lane_bits) % 64);
        auto block = (pos * lane_bits) / 64;

        for (const auto& ch : s1) {
            PM.insert(block, ch, block_pos);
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
 *
 * @tparam BlockBits number of characters stored per 64 bit word. The remaining high bits are always zero, so
 *   kernels can use them to catch the carry of an addition.
 * @tparam GroupSize number of 64 bit words per hashmap lookup for characters outside of 0-255. See
 *   BasicBlockPatternMatchVector
 */
template <size_t BlockBits = 64, size_t GroupSize = BlockPatternMatchVector::group_size>
struct MultiLongPatternStorage {
    using PatternMatchVectors = BasicBlockPatternMatchVector<GroupSize>;

    static_assert(BlockBits > 0 && BlockBits <= 64, "expected 0 < BlockBits <= 64");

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
     */
    MultiLongPatternStorage(size_t count)
        : input_count(count),
          pos(0),
          PM(ceil_div(count, get_lanes()), PatternMatchVectors(0)),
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
    void insert(const Range<InputIt1>& s1)
    {
        size_t len = s1.size();
        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");

        size_t group = pos / get_lanes();
        size_t lane = pos % get_lanes();
        str_lens[pos] = len;
        size_t blocks = ceil_div(len, BlockBits);
        if (blocks > group_blocks[group]) {
            group_blocks[group] = blocks;
            PM[group].grow(checked_mul(blocks, get_lanes()));
        }

        size_t i = 0;
        for (auto iter = s1.begin(); iter != s1.end(); ++iter, ++i) {
            size_t word = (i / BlockBits) * get_lanes() + lane;
            PM[group].insert(word, *iter, static_cast<int>(i % BlockBits));
        }
        pos++;
    }

    /**
     * @brief calls kernel(group_scores, PM, words, lens1) for every group of strings. PM only holds the
     * strings of the group. The 64 bit word of block b and lane j is word `b * lanes + j` of PM.
     */
    template <typename Kernel>
    void for_each_group(size_t* scores, size_t score_count, Kernel kernel) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        constexpr size_t lanes = get_lanes();
        for (size_t group = 0; group < group_blocks.size(); ++group)
            kernel(scores + group * lanes, PM[group], group_blocks[group], &str_lens[group * lanes]);
    }

    size_t input_count;
    size_t pos;
    std::vector<PatternMatchVectors> PM;
    /* blocks used by the longest string of each group */
    std::vector<size_t> group_blocks;
    std::vector<size_t> str_lens;
};

} // namespace detail
} // namespace rapidfuzz

#endif /* RAPIDFUZZ_SIMD */
