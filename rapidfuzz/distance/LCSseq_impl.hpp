/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/MultiSmallBandStorage.hpp"
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"
#include <cstring>
#include <limits>

#include "rapidfuzz/details/types.hpp"
#include <algorithm>
#include <array>

namespace rapidfuzz {
namespace detail {

template <bool RecordMatrix>
struct LCSseqResult;

template <>
struct LCSseqResult<true> {
    ShiftedBitMatrix<uint64_t> S;

    size_t sim;
};

template <>
struct LCSseqResult<false> {
    size_t sim;
};

template <bool RecordMatrix>
LCSseqResult<true>& getMatrixRef(LCSseqResult<RecordMatrix>& res)
{
#if RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE
    return res;
#else
    // this is a hack since the compiler doesn't know early enough that
    // this is never called when the types differ.
    // On C++17 this properly uses if constexpr
    assert(RecordMatrix);
    return reinterpret_cast<LCSseqResult<true>&>(res);
#endif
}

/*
 * An encoded mbleven model table.
 *
 * Each 8-bit integer represents an edit sequence, with using two
 * bits for a single operation.
 *
 * Each Row of 8 integers represent all possible combinations
 * of edit sequences for a gived maximum edit distance and length
 * difference between the two strings, that is below the maximum
 * edit distance
 *
 *   0x1 = 01 = DELETE,
 *   0x2 = 10 = INSERT
 *
 * 0x5 -> DEL + DEL
 * 0x6 -> DEL + INS
 * 0x9 -> INS + DEL
 * 0xA -> INS + INS
 */
static constexpr std::array<std::array<uint8_t, 6>, 14> lcs_seq_mbleven2018_matrix = {{
    /* max edit distance 1 */
    {0},
    /* case does not occur */ /* len_diff 0 */
    {0x01},                   /* len_diff 1 */
    /* max edit distance 2 */
    {0x09, 0x06}, /* len_diff 0 */
    {0x01},       /* len_diff 1 */
    {0x05},       /* len_diff 2 */
    /* max edit distance 3 */
    {0x09, 0x06},       /* len_diff 0 */
    {0x25, 0x19, 0x16}, /* len_diff 1 */
    {0x05},             /* len_diff 2 */
    {0x15},             /* len_diff 3 */
    /* max edit distance 4 */
    {0x96, 0x66, 0x5A, 0x99, 0x69, 0xA5}, /* len_diff 0 */
    {0x25, 0x19, 0x16},                   /* len_diff 1 */
    {0x65, 0x56, 0x95, 0x59},             /* len_diff 2 */
    {0x15},                               /* len_diff 3 */
    {0x55},                               /* len_diff 4 */
}};

template <typename InputIt1, typename InputIt2>
size_t lcs_seq_mbleven2018(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff)
{
    auto len1 = s1.size();
    auto len2 = s2.size();
    assert(len1 != 0);
    assert(len2 != 0);

    if (len1 < len2) return lcs_seq_mbleven2018(s2, s1, score_cutoff);

    auto len_diff = len1 - len2;
    size_t max_misses = len1 + len2 - 2 * score_cutoff;
    size_t ops_index = (max_misses + max_misses * max_misses) / 2 + len_diff - 1;
    auto& possible_ops = lcs_seq_mbleven2018_matrix[ops_index];
    size_t max_len = 0;

    for (uint8_t ops : possible_ops) {
        auto iter_s1 = s1.begin();
        auto iter_s2 = s2.begin();
        size_t cur_len = 0;

        if (!ops) break;

        while (iter_s1 != s1.end() && iter_s2 != s2.end()) {
            if (!char_equal(*iter_s1, *iter_s2)) {
                if (!ops) break;
                if (ops & 1)
                    iter_s1++;
                else if (ops & 2)
                    iter_s2++;
#if defined(__GNUC__) && !defined(__clang__) && !defined(__ICC) && __GNUC__ < 10
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wconversion"
#endif
                ops >>= 2;
#if defined(__GNUC__) && !defined(__clang__) && !defined(__ICC) && __GNUC__ < 10
#    pragma GCC diagnostic pop
#endif
            }
            else {
                cur_len++;
                iter_s1++;
                iter_s2++;
            }
        }

        max_len = std::max(max_len, cur_len);
    }

    return (max_len >= score_cutoff) ? max_len : 0;
}

#ifdef RAPIDFUZZ_SIMD
template <typename VecType, typename InputIt, int _lto_hack = RAPIDFUZZ_LTO_HACK>
void lcs_simd(MutableRange<size_t> scores, const BlockPatternMatchVector& block, const Range<InputIt>& s2,
              size_t score_cutoff) noexcept
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    auto score_iter = scores.begin();
    static constexpr size_t vecs = native_simd<uint64_t>::size;
    assert(block.size() % vecs == 0);

    static constexpr size_t interleaveCount = 3;

    size_t cur_vec = 0;
    for (; cur_vec + interleaveCount * vecs <= block.size(); cur_vec += interleaveCount * vecs) {
        std::array<native_simd<VecType>, interleaveCount> S;
        unroll<size_t, interleaveCount>([&](size_t j) { S[j] = static_cast<VecType>(-1); });

        for (const auto& ch : s2) {
            unroll<size_t, interleaveCount>([&](size_t j) {
                native_simd<VecType> Matches(block.get_row(cur_vec + j * vecs, ch));
                native_simd<VecType> u = S[j] & Matches;
                S[j] = (S[j] + u) | (S[j] - u);
            });
        }

        unroll<size_t, interleaveCount>([&](size_t j) {
            auto counts = popcount(~S[j]);
            unroll<size_t, counts.size()>([&](size_t i) {
                *score_iter = (counts[i] >= score_cutoff) ? static_cast<size_t>(counts[i]) : 0;
                score_iter++;
            });
        });
    }

    for (; cur_vec < block.size(); cur_vec += vecs) {
        native_simd<VecType> S = static_cast<VecType>(-1);

        for (const auto& ch : s2) {
            native_simd<VecType> Matches(block.get_row(cur_vec, ch));
            native_simd<VecType> u = S & Matches;
            S = (S + u) | (S - u);
        }

        auto counts = popcount(~S);
        unroll<size_t, counts.size()>([&](size_t i) {
            *score_iter = (counts[i] >= score_cutoff) ? static_cast<size_t>(counts[i]) : 0;
            score_iter++;
        });
    }
}

/* characters per 64 bit word used by lcs_simd_blockwise. The highest bit catches the borrow */
static constexpr size_t lcs_simd_block_bits = 63;

/* 64 bit words per hashmap lookup for wide characters (two blocks with AVX2). The lookups are expensive
 * compared to the few instructions per block, so more words than for the other scorers are worth it */
static constexpr size_t lcs_simd_group_size = 8;

/**
 * @brief calculates one block of a row in lcs_simd_blockwise
 *
 * The bit-parallel algorithm of Hyyrö calculates S' = (S + (S & M) + carry) | (S & ~M). There is no add
 * with carry for simd vectors, so the carry would have to be recovered from the operands of the addition.
 * With the complement T = ~S this is
 *
 *     T' = (T - (M & ~T) - borrow) & (T | M)
 *
 * The highest bit of T and M is always zero, since a block only stores 63 characters. So after the
 * subtraction this bit is the borrow for the next block, and the & clears it again.
 */
template <typename Vec>
RAPIDFUZZ_FORCE_INLINE Vec lcs_simd_block(const Vec& T, const Vec& Matches, Vec& borrow) noexcept
{
    Vec diff = T - andnot(Matches, T) - borrow;
    borrow = diff >> 63;
    return diff & (T | Matches);
}

/**
 * @brief processes the next Rows characters of s2 in lcs_simd_blockwise
 */
template <typename Vec, size_t Rows, typename PMV, typename InputIt2>
void lcs_simd_rows(uint64_t* state, const PMV& PM, size_t first_block, size_t last_block, InputIt2& iter_s2)
{
    static constexpr size_t lanes = Vec::size;
    static constexpr size_t group_size = PMV::group_size;
    static constexpr bool extended_ascii_only = PMV::template extended_ascii_only<iter_deref_t<InputIt2>>();
    static_assert(group_size % lanes == 0, "a vector has to be part of a single row");

    /* rows of the characters. For wide characters they only cover group_size words */
    const uint64_t* PM_rows[Rows] = {};
    auto load_rows = [&](size_t word) {
        InputIt2 iter = iter_s2;
        for (size_t row = 0; row < Rows; ++row, ++iter)
            PM_rows[row] = PM.get_row(word, *iter);
    };

    RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) load_rows(0);

    Vec borrow[Rows];
    unroll<size_t, Rows>([&](size_t row) { borrow[row] = static_cast<uint64_t>(0); });

    for (size_t block = first_block; block < last_block; ++block) {
        size_t word = block * lanes;
        size_t offset = word;
        RAPIDFUZZ_IF_CONSTEXPR (!extended_ascii_only) {
            offset = word % group_size;
            if (offset == 0 || block == first_block) load_rows(word - offset);
        }

        Vec T(&state[word]);
        unroll<size_t, Rows>(
            [&](size_t row) { T = lcs_simd_block(T, Vec(PM_rows[row] + offset), borrow[row]); });
        T.storeu(&state[word]);
    }

    for (size_t row = 0; row < Rows; ++row)
        ++iter_s2;
}

/**
 * @brief lcs_simd_blockwise for score cutoffs, where the Ukkonen band has at most lcs_simd_block_bits
 * diagonals. The band is stored in a single word per lane, which moves one character along the strings with
 * every row. Bit b of row i represents column i - band_width_right + b.
 *
 * Bits that leave the word are not changed by later rows, so they only have to be counted. Characters
 * outside of a string never match, so the lengths of the strings are not needed to keep track of the
 * similarity.
 *
 * @param scores      receives the similarity for every lane. It is only exact when it reaches the score
 * cutoff
 * @param max_misses  number of characters in s2, which are allowed to have no match for every lane. The
 *                    calculation stops once all lanes have more of them
 */
template <typename Vec, typename PMV, typename InputIt2>
void lcs_simd_small_band(size_t* scores, const PMV& PM, size_t words, const Range<InputIt2>& s2,
                         size_t band_width_left, size_t band_width_right, const ptrdiff_t* max_misses)
{
    static constexpr size_t lanes = Vec::size;
    static constexpr size_t block_bits = lcs_simd_block_bits;
    static constexpr size_t rows_per_check = 16;

    const size_t band_width = band_width_left + 1 + band_width_right;
    assert(band_width <= block_bits);

    const size_t len2 = s2.size();
    const Vec one(static_cast<uint64_t>(1));
    Vec T(static_cast<uint64_t>(0));
    Vec left_of_band(static_cast<uint64_t>(0));

    auto get_row = [&](size_t word, size_t row) { return Vec(PM.get_row(word * lanes, s2[row])); };

    auto next_row = [&](const Vec& Matches) {
        T = (T - andnot(Matches, T)) & (T | Matches);
        left_of_band += T & one;
        T = T >> 1;
    };

    auto update_scores = [&](size_t rows) {
        std::array<uint64_t, lanes> left;
        left_of_band.storeu(left.data());
        const auto counts = popcount(T);
        bool any_active = false;
        for (size_t j = 0; j < lanes; ++j) {
            scores[j] = static_cast<size_t>(left[j]) + static_cast<size_t>(counts[j]);
            any_active |= static_cast<ptrdiff_t>(rows - scores[j]) <= max_misses[j];
        }
        return any_active;
    };

    size_t row = 0;
    while (row < len2) {
        const size_t rows_end = std::min(len2, row + rows_per_check);

        /* the band starts in front of the strings */
        for (; row < std::min(rows_end, band_width_right); ++row)
            next_row(get_row(0, row) << static_cast<int>(band_width_right - row));

        while (row < rows_end) {
            const size_t word = (row - band_width_right) / block_bits;
            size_t shift = (row - band_width_right) % block_bits;
            if (word >= words) break;

            /* as long as possible read the band from a single word */
            size_t end = std::min(rows_end, row + (block_bits - shift));
            size_t single_end =
                (word + 1 == words)
                    ? end
                    : std::min(end, row + (block_bits - std::min(block_bits, shift + band_width - 1)));
            for (; row < single_end; ++row, ++shift)
                next_row(get_row(word, row) >> static_cast<int>(shift));
            for (; row < end; ++row, ++shift)
                next_row((get_row(word, row) >> static_cast<int>(shift)) |
                         (get_row(word + 1, row) << static_cast<int>(block_bits - shift)));
        }

        if (!update_scores(row)) return;
        if (row < rows_end) return;
    }
}

/**
 * @brief blockwise LCS similarity of a group of native_simd<uint64_t>::size strings (one per lane) against
 * s2. See MultiLongPatternStorage for the layout of the bitvectors.
 *
 * Multiple characters of s2 are processed per pass over the blocks. This saves most of the loads and stores
 * of the state and the dependency chains through the borrows of these rows run in parallel.
 *
 * @param scores         result array with `lanes` elements. Receives the similarity for every lane, or 0 when
 *                       it is below the score cutoff of the lane
 * @param score_cutoffs  score cutoff for every lane
 */
template <typename PMV, typename InputIt2>
void lcs_simd_blockwise(size_t* scores, const PMV& PM, size_t words, const size_t* lens1,
                        const Range<InputIt2>& s2, const size_t* score_cutoffs)
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    using Vec = native_simd<uint64_t>;
    static constexpr size_t lanes = Vec::size;
    static constexpr size_t rows_per_pass = 4;

    const size_t len2 = s2.size();

    /* the Ukkonen band is the union of the bands of all lanes, which can reach their score cutoff */
    size_t band_width_left = 0;
    size_t band_width_right = 0;
    bool active[lanes];
    bool any_active = false;
    for (size_t j = 0; j < lanes; ++j) {
        scores[j] = 0;
        active[j] = lens1[j] != 0 && score_cutoffs[j] <= std::min(lens1[j], len2);
        if (!active[j]) continue;

        any_active = true;
        band_width_left = std::max(band_width_left, lens1[j] - score_cutoffs[j]);
        band_width_right = std::max(band_width_right, len2 - score_cutoffs[j]);
    }

    if (!any_active) return;

    if (band_width_left + 1 + band_width_right <= lcs_simd_block_bits && words > 1) {
        ptrdiff_t max_misses[lanes];
        for (size_t j = 0; j < lanes; ++j)
            max_misses[j] = active[j] ? static_cast<ptrdiff_t>(len2 - score_cutoffs[j]) : -1;

        lcs_simd_small_band<Vec>(scores, PM, words, s2, band_width_left, band_width_right, max_misses);
        for (size_t j = 0; j < lanes; ++j)
            if (!active[j] || scores[j] < score_cutoffs[j]) scores[j] = 0;
        return;
    }

    std::vector<uint64_t> state(checked_mul(words, lanes), 0);

    /* blocks that are part of the band in at least one of the rows [row, last_row] */
    auto first_block = [&](size_t row) {
        return (row > band_width_right) ? (row - band_width_right) / lcs_simd_block_bits : 0;
    };
    auto last_block = [&](size_t last_row) {
        return std::min(words, (last_row + band_width_left) / lcs_simd_block_bits + 1);
    };

    auto iter_s2 = s2.begin();
    size_t row = 0;
    for (; row + rows_per_pass <= len2; row += rows_per_pass)
        lcs_simd_rows<Vec, rows_per_pass>(state.data(), PM, first_block(row),
                                          last_block(row + rows_per_pass - 1), iter_s2);

    for (; row < len2; ++row)
        lcs_simd_rows<Vec, 1>(state.data(), PM, first_block(row), last_block(row), iter_s2);

    for (size_t word = 0; word < state.size(); word += lanes) {
        auto counts = popcount(Vec(&state[word]));
        for (size_t j = 0; j < lanes; ++j)
            scores[j] += static_cast<size_t>(counts[j]);
    }

    for (size_t j = 0; j < lanes; ++j)
        if (scores[j] < score_cutoffs[j]) scores[j] = 0;
}

/**
 * @brief variant of lcs_simd_small_band with lanes of type T for the strings of a MultiSmallBandStorage. It
 * calculates the Indel distance (Indel = true) or the LCSseq distance (Indel = false) for max <= (W - 2) / 2
 * (W is the number of bits of T).
 *
 * The band has the 2 * max + 1 diagonals [-max, max], which are the same for all lanes. Bit b of row i
 * represents column i - max + b. The number of characters in s1 and s2 without a match only differs by the
 * difference of the lengths, so it is enough to count the rows without a new match. There is a new match in
 * the rows, where the subtraction of lcs_simd_block has a borrow for the next block.
 *
 * @param dists receives the distance for every lane, or max + 1 when it exceeds max
 */
template <bool Indel, typename T, typename InputIt2>
void lcs_simd_narrow_band(size_t* dists, const SmallBandBatch<T>& sb, const Range<InputIt2>& s2, size_t max)
{
    using V = typename SmallBandSimd<T>::type;
    using Storage = MultiSmallBandStorage<T>;
    static constexpr size_t lanes = V::size;
    static constexpr size_t W = static_cast<size_t>(Storage::W);
    static constexpr size_t words_per_vec = Storage::words_per_vec;
    static constexpr size_t rows_per_check = 8;
    assert(max <= Storage::max_cutoff);

    const size_t n = s2.size();
    const size_t shortest = sb.has_short ? 0 : sb.min_len;
    const size_t longest = sb.has_regular ? sb.max_len : Storage::max_cutoff;
    if (n + max < shortest || n > longest + max) {
        std::fill(dists, dists + lanes, max + 1);
        return;
    }

    auto make = [](size_t x) { return V(static_cast<T>(x)); };

    /* len1 - n + max modulo 2^W is in [0, 2 * max] for all lanes, where the lengths differ by at most max.
     * For strings with very different lengths this can be true as well, which is handled at the end */
    const V e = (V(sb.lens) | V(sb.short_lens)) - make(n) + make(max);
    const V slack = make(2 * max) - e;
    const V limit = Indel ? slack >> 1 : (slack & (make(max) > slack)) | (make(max) & (slack >= make(max)));
    V failed = e > make(2 * max);

    auto all_failed = [&]() {
        alignas(32) uint64_t arr[words_per_vec];
        failed.storeu(reinterpret_cast<T*>(arr));
        uint64_t all = ~UINT64_C(0);
        for (size_t j = 0; j < words_per_vec; ++j)
            all &= arr[j];
        return all == ~UINT64_C(0);
    };

    V state = make(0);
    V misses = make(0);
    size_t row = 0;
    auto iter_s2 = s2.begin();
    while (true) {
        if (all_failed()) {
            std::fill(dists, dists + lanes, max + 1);
            return;
        }
        if (row == n) break;

        for (const size_t end = std::min(n, row + rows_per_check); row < end; ++row, ++iter_s2) {
            /* the first register of every string is empty */
            const size_t start = W + row - max;
            const size_t word = sb.word_base + start / W * words_per_vec;
            const int shift = static_cast<int>(start % W);
            const V lo(sb.PM->get_row(word, *iter_s2));
            const V hi(sb.PM->get_row(word + words_per_vec, *iter_s2));
            const V Matches = (lo >> shift) | (hi << (static_cast<int>(W) - shift));

            const V u = andnot(Matches, state);
            misses -= state >= u;
            state = ((state - u) & (state | Matches)) >> 1;
        }
        failed |= misses > limit;
    }

    alignas(32) T misses_[lanes];
    (misses | failed).storeu(misses_);
    for (size_t j = 0; j < lanes; ++j) {
        const size_t len1 = sb.str_lens[j];
        const size_t sim = n - misses_[j];
        const size_t dist = Indel ? len1 + n - 2 * sim : std::max(len1, n) - sim;
        dists[j] = (misses_[j] <= max && dist <= max) ? dist : max + 1;
    }
}

#endif

template <size_t N, bool RecordMatrix, typename PMV, typename InputIt2>
auto lcs_unroll(const PMV& block, const Range<InputIt2>& s2, size_t score_cutoff = 0)
    -> LCSseqResult<RecordMatrix>
{
    static constexpr size_t group_size = PMV::group_size;
    static constexpr bool extended_ascii_only = PMV::template extended_ascii_only<iter_deref_t<InputIt2>>();
    static constexpr size_t row_count = (N + group_size - 1) / group_size;

    uint64_t S[N];
    unroll<size_t, N>([&](size_t i) { S[i] = ~UINT64_C(0); });

    LCSseqResult<RecordMatrix> res;
    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getMatrixRef(res);
        res_.S = ShiftedBitMatrix<uint64_t>(s2.size(), N, ~UINT64_C(0));
    }

    auto iter_s2 = s2.begin();
    for (size_t i = 0; i < s2.size(); ++i) {
        uint64_t carry = 0;
        /* 1 byte characters are read using get, which allows GCC to fold the row offset into the loads */
        const uint64_t* PM_rows[row_count] = {};
        unroll<size_t, extended_ascii_only ? 0 : row_count>(
            [&](size_t row) { PM_rows[row] = block.get_row(row * group_size, *iter_s2); });

        static constexpr size_t unroll_factor = 3;
        for (unsigned int j = 0; j < N / unroll_factor; ++j) {
            unroll<size_t, unroll_factor>([&](size_t word_) {
                size_t word = word_ + j * unroll_factor;
                uint64_t Matches = extended_ascii_only ? block.get(word, *iter_s2)
                                                       : PM_rows[word / group_size][word % group_size];
                uint64_t u = S[word] & Matches;
                uint64_t x = addc64(S[word], u, carry, &carry);
                S[word] = x | (S[word] - u);

                RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
                    auto& res_ = getMatrixRef(res);
                    res_.S[i][word] = S[word];
                }
            });
        }

        unroll<size_t, N % unroll_factor>([&](size_t word_) {
            size_t word = word_ + N / unroll_factor * unroll_factor;
            uint64_t Matches = extended_ascii_only ? block.get(word, *iter_s2)
                                                   : PM_rows[word / group_size][word % group_size];
            uint64_t u = S[word] & Matches;
            uint64_t x = addc64(S[word], u, carry, &carry);
            S[word] = x | (S[word] - u);

            RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
                auto& res_ = getMatrixRef(res);
                res_.S[i][word] = S[word];
            }
        });

        iter_s2++;
    }

    res.sim = 0;
    unroll<size_t, N>([&](size_t i) { res.sim += popcount(~S[i]); });

    if (res.sim < score_cutoff) res.sim = 0;

    return res;
}

/**
 * implementation is following the paper Bit-Parallel LCS-length Computation Revisited
 * from Heikki Hyyrö
 *
 * The paper refers to s1 as m and s2 as n
 */
template <bool RecordMatrix, typename PMV, typename InputIt2>
auto lcs_blockwise(const PMV& PM, size_t len1, const Range<InputIt2>& s2, size_t score_cutoff = 0)
    -> LCSseqResult<RecordMatrix>
{
    assert(score_cutoff <= len1);
    assert(score_cutoff <= s2.size());

    size_t word_size = sizeof(uint64_t) * 8;
    size_t words = PM.size();
    std::vector<uint64_t> S(words, ~UINT64_C(0));

    size_t band_width_left = len1 - score_cutoff;
    size_t band_width_right = s2.size() - score_cutoff;

    LCSseqResult<RecordMatrix> res;
    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getMatrixRef(res);
        size_t full_band = band_width_left + 1 + band_width_right;
        size_t full_band_words = std::min(words, full_band / word_size + 2);
        res_.S = ShiftedBitMatrix<uint64_t>(s2.size(), full_band_words, ~UINT64_C(0));
    }

    /* first_block is the index of the first block in Ukkonen band. */
    size_t first_block = 0;
    size_t last_block = std::min(words, ceil_div(band_width_left + 1, word_size));

    auto iter_s2 = s2.begin();
    for (size_t row = 0; row < s2.size(); ++row) {
        uint64_t carry = 0;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getMatrixRef(res);
            res_.S.set_offset(row, static_cast<ptrdiff_t>(first_block * word_size));
        }

        for (size_t word = first_block; word < last_block;) {
            const uint64_t* PM_row = PM.get_row(word, *iter_s2);
            size_t group_end = last_block;
            RAPIDFUZZ_IF_CONSTEXPR (!PMV::template extended_ascii_only<iter_deref_t<InputIt2>>())
                group_end = std::min(last_block, (word / PMV::group_size + 1) * PMV::group_size);

            for (; word < group_end; ++word) {
                const uint64_t Matches = *PM_row++;
                uint64_t Stemp = S[word];

                uint64_t u = Stemp & Matches;

                uint64_t x = addc64(Stemp, u, carry, &carry);
                S[word] = x | (Stemp - u);

                RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
                    auto& res_ = getMatrixRef(res);
                    res_.S[row][word - first_block] = S[word];
                }
            }
        }

        if (row > band_width_right) first_block = (row - band_width_right) / word_size;

        if (row + 2 + band_width_left <= len1) last_block = ceil_div(row + 2 + band_width_left, word_size);

        iter_s2++;
    }

    res.sim = 0;
    for (uint64_t Stemp : S)
        res.sim += popcount(~Stemp);

    if (res.sim < score_cutoff) res.sim = 0;

    return res;
}

template <typename PMV, typename InputIt2>
size_t longest_common_subsequence(const PMV& PM, size_t len1, const Range<InputIt2>& s2, size_t score_cutoff)
{
    assert(score_cutoff <= len1);
    assert(score_cutoff <= s2.size());

    size_t word_size = sizeof(uint64_t) * 8;
    size_t words = PM.size();
    size_t band_width_left = len1 - score_cutoff;
    size_t band_width_right = s2.size() - score_cutoff;
    size_t full_band = band_width_left + 1 + band_width_right;
    size_t full_band_words = std::min(words, full_band / word_size + 2);

    if (full_band_words < words) return lcs_blockwise<false>(PM, len1, s2, score_cutoff).sim;

    auto nr = ceil_div(len1, 64);
    switch (nr) {
    case 0: return 0;
    case 1: return lcs_unroll<1, false>(PM, s2, score_cutoff).sim;
    case 2: return lcs_unroll<2, false>(PM, s2, score_cutoff).sim;
    case 3: return lcs_unroll<3, false>(PM, s2, score_cutoff).sim;
    case 4: return lcs_unroll<4, false>(PM, s2, score_cutoff).sim;
    case 5: return lcs_unroll<5, false>(PM, s2, score_cutoff).sim;
    case 6: return lcs_unroll<6, false>(PM, s2, score_cutoff).sim;
    case 7: return lcs_unroll<7, false>(PM, s2, score_cutoff).sim;
    case 8: return lcs_unroll<8, false>(PM, s2, score_cutoff).sim;
    default: return lcs_blockwise<false>(PM, len1, s2, score_cutoff).sim;
    }
}

template <typename InputIt1, typename InputIt2>
size_t longest_common_subsequence(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff)
{
    if (s1.empty()) return 0;
    if (s1.size() <= 64)
        return longest_common_subsequence(PatternMatchVector(s1), s1.size(), s2, score_cutoff);

    if (s2.size() <= 64)
        return longest_common_subsequence(PatternMatchVector(s2), s2.size(), s1, score_cutoff);

    return longest_common_subsequence(BlockPatternMatchVector(s1), s1.size(), s2, score_cutoff);
}

/**
 * @brief one round of the O(ND) algorithm: extends all paths with d - 1 edits by one edit
 *
 * V[k] is the furthest x on diagonal k = x - y. The strings are accessed through a and b, so the same
 * function can be used for the reverse search on the reversed strings.
 *
 * @param touched
 *   true once a point reached the last row or column. As long as this did not happen no neighbour can be
 *   outside of the matrix, so the bounds checks can be skipped.
 * @return the furthest x of this round
 */
template <typename InputIt1, typename InputIt2>
ptrdiff_t lcs_myers_round(ptrdiff_t* V, ptrdiff_t d, ptrdiff_t len1, ptrdiff_t len2, ptrdiff_t k_lo,
                          ptrdiff_t k_hi, InputIt1 a, InputIt2 b, bool& touched)
{
    constexpr ptrdiff_t invalid = std::numeric_limits<ptrdiff_t>::min() / 4;
    ptrdiff_t max_x = 0;
    (void)d;

    if (!touched) {
        bool reached_end = false;
        for (ptrdiff_t k = k_lo; k <= k_hi; k += 2) {
            /* move down (from k + 1) or right (from k - 1). The neighbours outside of the explored
             * diagonals are invalid, so they are never chosen */
            ptrdiff_t x = std::max<ptrdiff_t>(V[k - 1] + 1, V[k + 1]);
            /* the end of the diagonal depends on k only */
            size_t limit = static_cast<size_t>(std::min<ptrdiff_t>(len1, len2 + k) - x);
            size_t snake = common_prefix_length(a + x, b + (x - k), limit);
            reached_end |= (snake == limit);
            x += static_cast<ptrdiff_t>(snake);
            V[k] = x;
            max_x = std::max(max_x, x);
        }
        touched = reached_end;
    }
    else {
        for (ptrdiff_t k = k_lo; k <= k_hi; k += 2) {
            ptrdiff_t x = std::max<ptrdiff_t>(V[k - 1] + 1, V[k + 1]);
            ptrdiff_t y = x - k;
            if (x < 0 || x > len1 || y < 0 || y > len2) {
                V[k] = invalid;
                continue;
            }

            size_t limit = static_cast<size_t>(std::min<ptrdiff_t>(len1 - x, len2 - y));
            x += static_cast<ptrdiff_t>(common_prefix_length(a + x, b + y, limit));
            V[k] = x;
            max_x = std::max(max_x, x);
        }
    }

    return max_x;
}

/**
 * @brief Indel distance using the bidirectional variant of the O(ND) algorithm of Myers (1986).
 *
 * For every edit distance d the furthest point reached on each diagonal is stored. Matching characters
 * are followed for free, so the runtime is O(N + D^2) when the differences are spread out and O(N * D) in
 * the worst case. This beats the bit-parallel algorithms when D << N, but is much slower when D is large.
 *
 * A forward search from the start and a reverse search from the end are advanced alternately until they
 * overlap. Each of them only needs to find about D / 2 edits, which halves the number of diagonals
 * (D^2 / 4 instead of D^2 / 2).
 */
template <typename InputIt1, typename InputIt2>
size_t lcs_seq_myers_bidirectional(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    using Char1 = iter_value_t<InputIt1>;
    using Char2 = iter_value_t<InputIt2>;

    if (abs_diff(s1.size(), s2.size()) > max) return max + 1;
    max = std::min(max, s1.size() + s2.size());

    const ptrdiff_t len1 = static_cast<ptrdiff_t>(s1.size());
    const ptrdiff_t len2 = static_cast<ptrdiff_t>(s2.size());
    const ptrdiff_t delta = len1 - len2;
    const bool delta_odd = (delta & 1) != 0;
    constexpr ptrdiff_t invalid = std::numeric_limits<ptrdiff_t>::min() / 4;

    /* the reverse search is a forward search on the reversed strings */
    std::vector<Char1> rev1(s1.size());
    std::vector<Char2> rev2(s2.size());
    std::reverse_copy(s1.begin(), s1.end(), rev1.begin());
    std::reverse_copy(s2.begin(), s2.end(), rev2.begin());
    const Char1* const rev1_first = rev1.data();
    const Char2* const rev2_first = rev2.data();

    /* every search only needs to find about half of the edits */
    const ptrdiff_t max_rounds = static_cast<ptrdiff_t>(max / 2) + 1;
    const ptrdiff_t half = max_rounds + 1;
    std::vector<ptrdiff_t> storage_f(static_cast<size_t>(2 * half + 3), invalid);
    std::vector<ptrdiff_t> storage_r(static_cast<size_t>(2 * half + 3), invalid);
    ptrdiff_t* const Vf = storage_f.data() + half + 1;
    ptrdiff_t* const Vr = storage_r.data() + half + 1;
    Vf[1] = 0;
    Vr[1] = 0;

    bool touched_f = false;
    bool touched_r = false;
    ptrdiff_t max_f = 0;
    ptrdiff_t max_r = 0;

    /* The searches overlap, when a point of the forward search is at or behind a point of the reverse
     * search on the same diagonal. A diagonal k of the forward search is diagonal delta - k for the reverse
     * search */
    auto overlap = [&](const ptrdiff_t* cur, const ptrdiff_t* other, ptrdiff_t k_lo, ptrdiff_t k_hi) {
        ptrdiff_t lo = std::max(k_lo, delta - half);
        const ptrdiff_t hi = std::min(k_hi, delta + half);
        if ((lo - k_lo) & 1) ++lo;
        for (ptrdiff_t k = lo; k <= hi; k += 2) {
            if (cur[k] + other[delta - k] >= len1) return true;
        }
        return false;
    };

    for (ptrdiff_t d = 0; d <= max_rounds; ++d) {
        /* diagonals outside of [-len2, len1] are outside of the matrix.
         * Only diagonals with the same parity as d are reachable */
        const ptrdiff_t k_lo = std::max<ptrdiff_t>(-d, -len2 + ((d + len2) & 1));
        const ptrdiff_t k_hi = std::min<ptrdiff_t>(d, len1 - ((d + len1) & 1));

        max_f = lcs_myers_round(Vf, d, len1, len2, k_lo, k_hi, s1.begin(), s2.begin(), touched_f);
        /* odd delta: the search ends in a forward round, using the reverse round before it */
        if (delta_odd && d > 0 && max_f + max_r >= len1 && overlap(Vf, Vr, k_lo, k_hi)) {
            size_t dist = static_cast<size_t>(2 * d - 1);
            return (dist <= max) ? dist : max + 1;
        }

        max_r = lcs_myers_round(Vr, d, len1, len2, k_lo, k_hi, rev1_first, rev2_first, touched_r);
        /* even delta: the search ends in a reverse round, using the forward round of the same d */
        if (!delta_odd && max_f + max_r >= len1 && overlap(Vr, Vf, k_lo, k_hi)) {
            size_t dist = static_cast<size_t>(2 * d);
            return (dist <= max) ? dist : max + 1;
        }
    }

    return max + 1;
}

/**
 * The O(ND) algorithm is only faster than the bit-parallel algorithms for few differences. So it is only
 * used when the score cutoff limits the number of differences to a small fraction of the length, where
 * it was measured to be faster than the banded bit-parallel algorithm. It uses direct comparisons of the
 * characters, which are only fast for pointers to the same integral type. Wider characters make the
 * bit-parallel algorithm slower, so more differences are allowed for them.
 *
 * @return true when sim was calculated
 */
template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<use_word_compare<InputIt1, InputIt2>::value, bool>
lcs_seq_try_myers(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff, size_t& sim)
{
    constexpr size_t min_len = 256;
    size_t len1 = s1.size();
    size_t len2 = s2.size();
    if (std::min(len1, len2) < min_len) return false;

    size_t max_misses = len1 + len2 - 2 * score_cutoff;
    size_t budget = std::max(len1, len2) / (sizeof(iter_value_t<InputIt1>) == 1 ? 40 : 25);
    if (max_misses > budget) return false;

    size_t dist = lcs_seq_myers_bidirectional(s1, s2, max_misses);
    sim = (dist <= max_misses) ? (len1 + len2 - dist) / 2 : 0;
    return true;
}

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<!use_word_compare<InputIt1, InputIt2>::value, bool>
lcs_seq_try_myers(const Range<InputIt1>&, const Range<InputIt2>&, size_t, size_t&)
{
    return false;
}

template <typename InputIt1, typename InputIt2>
size_t lcs_seq_similarity(const BlockPatternMatchVector& block, Range<InputIt1> s1, Range<InputIt2> s2,
                          size_t score_cutoff)
{
    auto len1 = s1.size();
    auto len2 = s2.size();

    if (score_cutoff > len1 || score_cutoff > len2) return 0;

    size_t max_misses = len1 + len2 - 2 * score_cutoff;

    /* no edits are allowed */
    if (max_misses == 0 || (max_misses == 1 && len1 == len2)) return s1 == s2 ? len1 : 0;

    if (max_misses < abs_diff(len1, len2)) return 0;

    // do this first, since we can not remove any affix in encoded form
    if (max_misses >= 5) return longest_common_subsequence(block, s1.size(), s2, score_cutoff);

    /* common affix does not effect Levenshtein distance */
    StringAffix affix = remove_common_affix(s1, s2);
    size_t lcs_sim = affix.prefix_len + affix.suffix_len;
    if (!s1.empty() && !s2.empty()) {
        size_t adjusted_cutoff = score_cutoff >= lcs_sim ? score_cutoff - lcs_sim : 0;
        lcs_sim += lcs_seq_mbleven2018(s1, s2, adjusted_cutoff);
    }

    return (lcs_sim >= score_cutoff) ? lcs_sim : 0;
}

template <typename InputIt1, typename InputIt2>
size_t lcs_seq_similarity(Range<InputIt1> s1, Range<InputIt2> s2, size_t score_cutoff)
{
    auto len1 = s1.size();
    auto len2 = s2.size();

    // Swapping the strings so the second string is shorter
    if (len1 < len2) return lcs_seq_similarity(s2, s1, score_cutoff);

    if (score_cutoff > len1 || score_cutoff > len2) return 0;

    size_t max_misses = len1 + len2 - 2 * score_cutoff;

    /* no edits are allowed */
    if (max_misses == 0 || (max_misses == 1 && len1 == len2)) return s1 == s2 ? len1 : 0;

    if (max_misses < abs_diff(len1, len2)) return 0;

    /* common affix does not effect Levenshtein distance */
    StringAffix affix = remove_common_affix(s1, s2);
    size_t lcs_sim = affix.prefix_len + affix.suffix_len;
    if (s1.size() && s2.size()) {
        size_t adjusted_cutoff = score_cutoff >= lcs_sim ? score_cutoff - lcs_sim : 0;
        size_t sim = 0;
        if (max_misses < 5)
            lcs_sim += lcs_seq_mbleven2018(s1, s2, adjusted_cutoff);
        else if (lcs_seq_try_myers(s1, s2, adjusted_cutoff, sim))
            lcs_sim += sim;
        else
            lcs_sim += longest_common_subsequence(s1, s2, adjusted_cutoff);
    }

    return (lcs_sim >= score_cutoff) ? lcs_sim : 0;
}

/**
 * @brief recover alignment from bitparallel LCS matrix
 */
template <typename InputIt1, typename InputIt2>
void recover_alignment(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                       const LCSseqResult<true>& matrix, size_t src_pos, size_t dest_pos, size_t editop_pos)
{
    size_t len1 = s1.size();
    size_t len2 = s2.size();
    size_t dist = len1 + len2 - 2 * matrix.sim;

#ifndef NDEBUG
    size_t band_width_right = s2.size() - matrix.sim;
#endif

    auto col = len1;
    auto row = len2;

    while (row && col) {
        /* Deletion */
        if (matrix.S.test_bit(row - 1, col - 1)) {
            assert(dist > 0);
            assert(static_cast<ptrdiff_t>(col) >=
                   static_cast<ptrdiff_t>(row) - static_cast<ptrdiff_t>(band_width_right));
            dist--;
            col--;
            editops[editop_pos + dist].type = EditType::Delete;
            editops[editop_pos + dist].src_pos = col + src_pos;
            editops[editop_pos + dist].dest_pos = row + dest_pos;
        }
        else {
            row--;

            /* Insertion */
            if (row && !(matrix.S.test_bit(row - 1, col - 1))) {
                assert(dist > 0);
                dist--;
                editops[editop_pos + dist].type = EditType::Insert;
                editops[editop_pos + dist].src_pos = col + src_pos;
                editops[editop_pos + dist].dest_pos = row + dest_pos;
            }
            /* Match */
            else {
                col--;
                assert(char_equal(s1[col], s2[row]));
            }
        }
    }

    while (col) {
        dist--;
        col--;
        editops[editop_pos + dist].type = EditType::Delete;
        editops[editop_pos + dist].src_pos = col + src_pos;
        editops[editop_pos + dist].dest_pos = row + dest_pos;
    }

    while (row) {
        dist--;
        row--;
        editops[editop_pos + dist].type = EditType::Insert;
        editops[editop_pos + dist].src_pos = col + src_pos;
        editops[editop_pos + dist].dest_pos = row + dest_pos;
    }
}

template <typename InputIt1, typename InputIt2>
LCSseqResult<true> lcs_matrix(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
{
    size_t nr = ceil_div(s1.size(), 64);
    switch (nr) {
    case 0:
    {
        LCSseqResult<true> res;
        res.sim = 0;
        return res;
    }
    case 1: return lcs_unroll<1, true>(PatternMatchVector(s1), s2);
    case 2: return lcs_unroll<2, true>(BlockPatternMatchVector(s1), s2);
    case 3: return lcs_unroll<3, true>(BlockPatternMatchVector(s1), s2);
    case 4: return lcs_unroll<4, true>(BlockPatternMatchVector(s1), s2);
    case 5: return lcs_unroll<5, true>(BlockPatternMatchVector(s1), s2);
    case 6: return lcs_unroll<6, true>(BlockPatternMatchVector(s1), s2);
    case 7: return lcs_unroll<7, true>(BlockPatternMatchVector(s1), s2);
    case 8: return lcs_unroll<8, true>(BlockPatternMatchVector(s1), s2);
    default: return lcs_blockwise<true>(BlockPatternMatchVector(s1), s1.size(), s2);
    }
}

inline size_t lcs_cutoff_from_max_dist(size_t len1, size_t len2, size_t max)
{
    assert(max >= abs_diff(len1, len2));
    if (max >= len1 + len2) return 0;
    return (len1 + len2 - max + 1) / 2;
}

template <typename InputIt1, typename InputIt2>
LCSseqResult<true> lcs_matrix_banded(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    size_t cutoff = lcs_cutoff_from_max_dist(s1.size(), s2.size(), max);
    size_t band_width = (s1.size() - cutoff) + 1 + (s2.size() - cutoff);
    size_t words = ceil_div(s1.size(), 64);
    if (cutoff == 0 || band_width / 64 + 2 >= words) return lcs_matrix(s1, s2);

    return lcs_blockwise<true>(BlockPatternMatchVector(s1), s1.size(), s2, cutoff);
}

template <typename InputIt1, typename InputIt2>
std::vector<size_t> lcs_row(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max, size_t stop_row)
{
    assert(stop_row < s2.size());

    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_deref_t<InputIt2>>();
    const size_t word_size = sizeof(uint64_t) * 8;
    size_t len1 = s1.size();
    size_t words = ceil_div(len1, word_size);
    std::vector<size_t> scores(len1 + 1, 0);
    if (words == 0) return scores;

    size_t cutoff = lcs_cutoff_from_max_dist(len1, s2.size(), max);
    size_t band_width_left = len1 - cutoff;
    size_t band_width_right = s2.size() - cutoff;

    BlockPatternMatchVector PM(s1);
    std::vector<uint64_t> S(words, ~UINT64_C(0));

    /* first_block is the index of the first block in Ukkonen band. */
    size_t first_block = 0;
    size_t last_block = std::min(words, ceil_div(band_width_left + 1, word_size));

    auto iter_s2 = s2.begin();
    for (size_t row = 0; row <= stop_row; ++row) {
        uint64_t carry = 0;
        const uint64_t* PM_row = nullptr;
        for (size_t word = first_block; word < last_block; ++word) {
            if (!extended_ascii_only &&
                (word == first_block || word % BlockPatternMatchVector::group_size == 0))
                PM_row = PM.get_row(word, *iter_s2);
            const uint64_t Matches = extended_ascii_only ? PM.get(word, *iter_s2) : *PM_row++;
            uint64_t Stemp = S[word];
            uint64_t u = Stemp & Matches;
            uint64_t x = addc64(Stemp, u, carry, &carry);
            S[word] = x | (Stemp - u);
        }

        if (row > band_width_right) first_block = (row - band_width_right) / word_size;

        if (row + 2 + band_width_left <= len1) last_block = ceil_div(row + 2 + band_width_left, word_size);

        iter_s2++;
    }

    for (size_t i = 0; i < len1; ++i) {
        bool bit = (S[i / word_size] >> (i % word_size)) & 1;
        scores[i + 1] = scores[i] + (bit ? 0 : 1);
    }

    return scores;
}

template <typename InputIt1, typename InputIt2>
void lcs_align(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
               size_t max = std::numeric_limits<size_t>::max(), size_t src_pos = 0, size_t dest_pos = 0,
               size_t editop_pos = 0)
{
    /* upper bound */
    max = std::min(max, s1.size() + s2.size());

    LCSseqResult<true> matrix;
    if (s1.empty() || s2.empty())
        matrix.sim = 0;
    else
        matrix = lcs_matrix_banded(s1, s2, max);

    size_t dist = s1.size() + s2.size() - 2 * matrix.sim;
    assert(dist <= max);
    if (dist != 0) {
        if (editops.size() == 0) editops.resize(dist);

        recover_alignment(editops, s1, s2, matrix, src_pos, dest_pos, editop_pos);
    }
}

struct LCSHirschbergPos {
    size_t left_sim;
    size_t right_sim;
    size_t s1_mid;
    size_t s2_mid;
};

template <typename InputIt1, typename InputIt2>
LCSHirschbergPos find_lcs_hirschberg_pos(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    assert(s2.size() > 1);

    LCSHirschbergPos hpos = {};
    size_t len1 = s1.size();
    size_t len2 = s2.size();
    hpos.s2_mid = len2 / 2;

    size_t left_size = hpos.s2_mid;
    size_t right_size = len2 - left_size;
    auto left = lcs_row(s1, s2, max, left_size - 1);
    auto right = lcs_row(s1.reversed(), s2.reversed(), max, right_size - 1);

    /* only positions inside the band are valid */
    size_t cutoff = lcs_cutoff_from_max_dist(len1, len2, max);
    size_t band_left = len1 - cutoff;
    size_t band_right = len2 - cutoff;
    size_t first = hpos.s2_mid > band_right ? hpos.s2_mid - band_right : 0;
    size_t last = std::min(len1, hpos.s2_mid + band_left);

    size_t best = 0;
    bool found = false;
    for (size_t i = first; i <= last; ++i) {
        size_t sim = left[i] + right[len1 - i];
        if (!found || sim > best) {
            found = true;
            best = sim;
            hpos.left_sim = left[i];
            hpos.right_sim = right[len1 - i];
            hpos.s1_mid = i;
        }
    }

    assert(found);
    /* the upper bound was too small */
    if (len1 + len2 - 2 * best > max && max < len1 + len2)
        return find_lcs_hirschberg_pos(s1, s2, max * 2);
    else {
        assert(lcs_seq_similarity(s1, s2, 0) == hpos.left_sim + hpos.right_sim);
        return hpos;
    }
}

template <typename InputIt1, typename InputIt2>
void lcs_align_hirschberg(Editops& editops, Range<InputIt1> s1, Range<InputIt2> s2, size_t src_pos = 0,
                          size_t dest_pos = 0, size_t editop_pos = 0,
                          size_t max = std::numeric_limits<size_t>::max())
{
    /* prefix and suffix are no-ops, which do not need to be added to the editops */
    StringAffix affix = remove_common_affix(s1, s2);
    src_pos += affix.prefix_len;
    dest_pos += affix.prefix_len;

    if (s1.empty() && s2.empty()) return;

    max = std::min(max, s1.size() + s2.size());

    /* size of the (banded) bit matrix in bytes */
    size_t cutoff = lcs_cutoff_from_max_dist(s1.size(), s2.size(), max);
    size_t band_width = (s1.size() - cutoff) + 1 + (s2.size() - cutoff);
    size_t band_words = std::min(ceil_div(s1.size(), 64), band_width / 64 + 2);
    size_t matrix_size = saturating_mul(band_words * 8, s2.size());
    if (matrix_size < 1024 * 1024 || s1.size() < 65 || s2.size() < 10) {
        lcs_align(editops, s1, s2, max, src_pos, dest_pos, editop_pos);
    }
    /* Hirschbergs algorithm */
    else {
        auto hpos = find_lcs_hirschberg_pos(s1, s2, max);
        size_t left_dist = hpos.s1_mid + hpos.s2_mid - 2 * hpos.left_sim;
        size_t right_dist = (s1.size() - hpos.s1_mid) + (s2.size() - hpos.s2_mid) - 2 * hpos.right_sim;

        if (editops.size() == 0) editops.resize(left_dist + right_dist);

        lcs_align_hirschberg(editops, s1.subseq(0, hpos.s1_mid), s2.subseq(0, hpos.s2_mid), src_pos, dest_pos,
                             editop_pos, left_dist);
        lcs_align_hirschberg(editops, s1.subseq(hpos.s1_mid), s2.subseq(hpos.s2_mid), src_pos + hpos.s1_mid,
                             dest_pos + hpos.s2_mid, editop_pos + left_dist, right_dist);
    }
}

template <typename InputIt1, typename InputIt2>
Editops lcs_seq_editops(Range<InputIt1> s1, Range<InputIt2> s2, size_t score_hint)
{
    Editops editops;
    size_t max = std::numeric_limits<size_t>::max();

    /* score_hint leads to calculating the distance twice
     * 1) to find the real distance, which allows a band in the second step
     * 2) to find the alignment
     * this is only worth it when a large part of the matrix can be skipped.
     * Without a score_hint the alignment is calculated directly. */
    size_t len1 = s1.size();
    size_t len2 = s2.size();
    if (score_hint != std::numeric_limits<size_t>::max() && 2 * score_hint < std::max(len1, len2)) {
        /* a wrong hint only affects the runtime and never the result */
        size_t guess = std::max<size_t>({abs_diff(len1, len2), score_hint, 64});
        while (guess < std::max(len1, len2) / 4) {
            size_t cutoff = lcs_cutoff_from_max_dist(len1, len2, guess);
            size_t sim = lcs_seq_similarity(s1, s2, cutoff);
            if (sim >= cutoff) {
                max = len1 + len2 - 2 * sim;
                break;
            }
            guess *= 2;
        }
    }

    lcs_align_hirschberg(editops, s1, s2, 0, 0, 0, max);
    editops.set_src_len(s1.size());
    editops.set_dest_len(s2.size());
    return editops;
}

class LCSseq : public SimilarityBase<LCSseq, size_t, 0, std::numeric_limits<int64_t>::max()> {
    friend SimilarityBase<LCSseq, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend NormalizedMetricBase<LCSseq>;

    template <typename InputIt1, typename InputIt2>
    static size_t maximum(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
    {
        return std::max(s1.size(), s2.size());
    }

    template <typename InputIt1, typename InputIt2>
    static size_t _similarity(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff,
                              size_t)
    {
        return lcs_seq_similarity(s1, s2, score_cutoff);
    }
};

} // namespace detail
} // namespace rapidfuzz
