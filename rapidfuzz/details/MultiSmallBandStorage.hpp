/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/simd.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

#ifdef RAPIDFUZZ_SIMD

namespace rapidfuzz {
namespace detail {

template <typename T>
struct SmallBandSimd {
#    ifdef RAPIDFUZZ_AVX2
    using type = simd_avx2::native_simd<T>;
#    elif defined(RAPIDFUZZ_NEON)
    using type = simd_neon::native_simd<T>;
#    else
    using type = simd_sse2::native_simd<T>;
#    endif
};

template <typename T>
struct SmallBandBatch {
    const BlockPatternMatchVector* PM;
    size_t word_base;
    /* len modulo 2^W and an all ones mask of strings with more than max_cutoff characters, otherwise 0 */
    const T* lens;
    const T* regular;
    /* len and 1 << (len - 1) of strings with at most max_cutoff characters, otherwise 0 */
    const T* short_lens;
    const T* short_masks;
    /* length of every string of the batch */
    const size_t* str_lens;
    size_t min_len;
    size_t max_len;
    bool has_regular;
    bool has_short;
};

/**
 * @brief bitvectors of strings for the small band algorithm with lanes of type T, which supports score
 * cutoffs up to (W - 2) / 2 (3 for uint8_t, 7 for uint16_t, 15 for uint32_t), since the band has to fit into
 * a lane.
 *
 * Uses the layout of MultiShortPatternStorage with MaxLen = W, with one register per W characters of a
 * string. The first register of every string is empty.
 *
 * Strings are processed in batches of batch_size strings.
 */
template <typename T>
struct MultiSmallBandStorage {
    static_assert(std::is_unsigned<T>::value && sizeof(T) <= 8, "T has to be an unsigned integer type");

    using Simd = typename SmallBandSimd<T>::type;

    static constexpr int W = static_cast<int>(8 * sizeof(T));
    static constexpr size_t max_cutoff = static_cast<size_t>((W - 2) / 2);
    static constexpr size_t batch_size = static_cast<size_t>(Simd::size);
    static constexpr size_t words_per_vec = batch_size * sizeof(T) / 8;

    /**
     * @param count number of strings, that are going to be inserted
     * @param max_len length of the longest string, that is going to be inserted
     */
    MultiSmallBandStorage(size_t count, size_t max_len)
        : input_count(count),
          pos(0),
          longest_len(max_len),
          blocks(ceil_div(max_len, static_cast<size_t>(W)) + 3),
          PM(checked_mul(ceil_div(count, batch_size), blocks, words_per_vec, 64)),
          str_lens(result_count(), 0),
          lens(result_count(), 0),
          regular(result_count(), 0),
          short_lens(result_count(), 0),
          short_masks(result_count(), 0),
          min_lens(batch_count(), 0),
          max_lens(batch_count(), 0),
          has_regular(batch_count(), 0),
          has_short(batch_count(), 0)
    {}

    /* number of results, which are written (multiple of batch_size) */
    static constexpr size_t result_count(size_t count)
    {
        return ceil_div(count, batch_size) * batch_size;
    }

    size_t result_count() const
    {
        return result_count(input_count);
    }

    size_t batch_count() const
    {
        return ceil_div(input_count, batch_size);
    }

    template <typename InputIt1>
    void insert(InputIt1 first1, InputIt1 last1)
    {
        const size_t len = static_cast<size_t>(std::distance(first1, last1));
        if (pos >= input_count) throw std::invalid_argument("out of bounds insert");
        if (len > longest_len) throw std::invalid_argument("string longer than longest_len");

        const size_t batch = pos / batch_size;
        const size_t lane = pos % batch_size;
        str_lens[pos] = len;

        for (size_t i = 0; first1 != last1; ++first1, ++i) {
            const size_t word = (batch * blocks + i / W + 1) * words_per_vec + (lane * W) / 64;
            PM.insert(word, *first1, static_cast<int>((lane * W) % 64 + i % W));
        }

        pos++;
        if (lane + 1 == batch_size || pos == input_count) finish_batch(batch);
    }

    /* calls kernel(scores + b * batch_size, batch) for every batch */
    template <typename Func>
    void for_each_batch(size_t* scores, Func&& kernel) const
    {
        for (size_t b = 0; b < batch_count(); ++b)
            kernel(scores + b * batch_size, batch(b));
    }

    SmallBandBatch<T> batch(size_t b) const noexcept
    {
        const size_t first = b * batch_size;
        return SmallBandBatch<T>{&PM,
                                 b * blocks * words_per_vec,
                                 &lens[first],
                                 &regular[first],
                                 &short_lens[first],
                                 &short_masks[first],
                                 &str_lens[first],
                                 min_lens[b],
                                 max_lens[b],
                                 has_regular[b] != 0,
                                 has_short[b] != 0};
    }

    size_t input_count;
    size_t pos;
    size_t longest_len;
    size_t blocks;
    BlockPatternMatchVector PM;
    std::vector<size_t> str_lens;

private:
    void finish_batch(size_t b)
    {
        const size_t begin = b * batch_size;
        const size_t end = std::min(pos, begin + batch_size);

        size_t min_len = std::numeric_limits<size_t>::max();
        size_t max_len = 0;
        for (size_t t = begin; t < end; ++t) {
            if (str_lens[t] <= max_cutoff) continue;
            min_len = std::min(min_len, str_lens[t]);
            max_len = std::max(max_len, str_lens[t]);
        }

        for (size_t t = begin; t < end; ++t) {
            const size_t len = str_lens[t];
            if (len > max_cutoff) {
                lens[t] = static_cast<T>(len);
                regular[t] = static_cast<T>(~static_cast<T>(0));
                has_regular[b] = 1;
            }
            else {
                short_lens[t] = static_cast<T>(len);
                short_masks[t] = len ? static_cast<T>(UINT64_C(1) << (len - 1)) : static_cast<T>(0);
                has_short[b] = 1;
            }
        }
        min_lens[b] = min_len;
        max_lens[b] = max_len;
    }

    std::vector<T> lens;
    std::vector<T> regular;
    std::vector<T> short_lens;
    std::vector<T> short_masks;
    std::vector<size_t> min_lens;
    std::vector<size_t> max_lens;
    std::vector<uint8_t> has_regular;
    std::vector<uint8_t> has_short;
};

} // namespace detail
} // namespace rapidfuzz

#endif /* RAPIDFUZZ_SIMD */
