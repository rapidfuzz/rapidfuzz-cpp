/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#include "rapidfuzz/details/GrowingHashmap.hpp"
#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"
#include <cassert>
#include <cstddef>
#include <limits>
#include <numeric>

namespace rapidfuzz {
namespace detail {

template <typename IntType>
struct RowId {
    IntType val = -1;
    friend bool operator==(const RowId& lhs, const RowId& rhs)
    {
        return lhs.val == rhs.val;
    }

    friend bool operator!=(const RowId& lhs, const RowId& rhs)
    {
        return !(lhs == rhs);
    }
};

/*
 * Bit-parallel implementation of the unrestricted Damerau-Levenshtein distance for len1 <= 64.
 *
 * It extends the algorithm of Hyyroe (2003), which calculates the OSA distance, with a transposition
 * that can be preceded by deletions or followed by insertions. Based on
 * "An O(N) bit-parallel algorithm for the unrestricted Damerau-Levenshtein distance"
 * from Heikki Vesalainen (2026, https://doi.org/10.5281/zenodo.19255200).
 * Besides VP / VN it keeps two additional bit vectors:
 *  - TXI: rows, where a transposition can be completed by a later match (transposition before inserts)
 *  - TX:  rows, where a transposition ends in the current column
 * Transpositions with deletions in between are found by carrying a bit through VP using an addition.
 * Variable names follow the paper, where PM_old is eq_1.
 */
template <typename PM_Vec, typename InputIt2>
size_t damerau_levenshtein_bitparallel_word(const PM_Vec& PM, size_t len1, const Range<InputIt2>& s2)
{
    assert(len1 != 0 && len1 <= 64);

    uint64_t VP = ~UINT64_C(0);
    uint64_t VN = 0;
    uint64_t PM_old = 0;
    uint64_t TX = 0;
    uint64_t TXI = 0;
    size_t dist = len1;

    const uint64_t mask = UINT64_C(1) << (len1 - 1);

    for (const auto& ch : s2) {
        uint64_t PM_j = PM.get(0, ch);

        uint64_t TXD = PM_old & ((((PM_j & ~TX) << 1) + (VP & ~(PM_old | PM_j))));
        TX = TXD | ((TXI & PM_j) << 1);
        uint64_t D0 = (((PM_j & VP) + VP) ^ VP) | PM_j | VN | TX;
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = VP & D0;
        TXI = ((PM_j >> 1) & ~TX) | (TXI & HP);

        dist += bool(HP & mask);
        dist -= bool(HN & mask);

        HP = (HP << 1) | 1;
        HN = (HN << 1);
        VP = HN | ~(D0 | HP);
        VN = HP & D0;
        PM_old = PM_j;
    }

    return dist;
}

#ifdef RAPIDFUZZ_SIMD
/*
 * Bit-parallel Damerau-Levenshtein distance (see damerau_levenshtein_bitparallel_word) for
 * native_simd<VecType>::size strings in parallel. Every lane contains the bit vectors of a different first
 * string (<= bit width of VecType characters), all lanes are compared to the same string s2.
 */
template <typename VecType, typename InputIt, int _lto_hack = RAPIDFUZZ_LTO_HACK>
void damerau_levenshtein_bitparallel_simd(MutableRange<size_t> scores, const BlockPatternMatchVector& block,
                                          const VecType* s1_lengths, const VecType* s1_masks,
                                          const Range<InputIt>& s2, size_t score_cutoff) noexcept
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t alignment = native_simd<VecType>::alignment;
    static constexpr size_t vec_width = native_simd<VecType>::size;
    static constexpr size_t vecs = native_simd<uint64_t>::size;
    assert(block.size() % vecs == 0);

    native_simd<VecType> zero(VecType(0));
    native_simd<VecType> one(1);
    size_t result_index = 0;

    for (size_t cur_vec = 0; cur_vec < block.size(); cur_vec += vecs) {
        /* VP is set to 1^m */
        native_simd<VecType> VP(static_cast<VecType>(-1));
        native_simd<VecType> VN(VecType(0));
        native_simd<VecType> PM_j_old(VecType(0));
        native_simd<VecType> TX(VecType(0));
        native_simd<VecType> TXI(VecType(0));

        native_simd<VecType> currDist(s1_lengths + result_index);
        /* mask used when computing D[m,j] in the paper 10^(m-1) */
        native_simd<VecType> mask(s1_masks + result_index);

        for (const auto& ch : s2) {
            native_simd<VecType> PM_j(block.get_row(cur_vec, ch));

            /* transposition with deletions in between (carried through VP by the addition) and
             * transposition with insertions in between (kept in TXI) */
            auto TXD = PM_j_old & (((andnot(PM_j, TX)) << 1) + andnot(VP, PM_j_old | PM_j));
            TX = TXD | ((TXI & PM_j) << 1);

            auto D0 = (((PM_j & VP) + VP) ^ VP) | PM_j | VN | TX;
            auto HP = VN | ~(D0 | VP);
            auto HN = VP & D0;
            TXI = andnot(PM_j >> 1, TX) | (TXI & HP);

            currDist += andnot(one, (HP & mask) == zero);
            currDist -= andnot(one, (HN & mask) == zero);

            HP = (HP << 1) | one;
            HN = (HN << 1);

            VP = HN | ~(D0 | HP);
            VN = HP & D0;
            PM_j_old = PM_j;
        }

        alignas(alignment) std::array<VecType, vec_width> distances;
        currDist.store(distances.data());

        /* the counters store the distance modulo 2^bits. It lies in [min_dist, min_dist + len1] and len1
         * always fits into VecType, so it can be restored from min_dist. Empty strings are not handled by the
         * counters */
        for (size_t i = 0; i < vec_width; ++i) {
            size_t len1 = static_cast<size_t>(s1_lengths[result_index]);
            size_t min_dist = abs_diff(len1, s2.size());
            size_t score = len1 ? min_dist + static_cast<size_t>(static_cast<VecType>(
                                                 distances[i] - static_cast<VecType>(min_dist)))
                                : s2.size();
            scores[result_index] = (score <= score_cutoff) ? score : score_cutoff + 1;
            result_index++;
        }
    }
}

/*
 * Blockwise Damerau-Levenshtein distance (see damerau_levenshtein_bitparallel_block) of a group of
 * native_simd<uint64_t>::size strings (one per lane) against s2. See MultiLongPatternStorage for the layout of
 * the bit vectors.
 *
 * The band only depends on the diagonals, so all lanes process the same blocks in every column. It is the
 * union of the bands of all lanes. Instead of tracking the score of the last row of every lane, the distance
 * is calculated from the vertical deltas in the final column: D[m][n] = D[0][n] + sum(VP) - sum(VN).
 *
 * @param dists   result array with `lanes` elements. Receives the distance for every lane, or max + 1 when
 *                it exceeds max
 */
template <typename InputIt2>
void damerau_levenshtein_simd_blockwise(size_t* dists, const BlockPatternMatchVector& PM, size_t word_offset,
                                        size_t words, const size_t* lens1, const Range<InputIt2>& s2,
                                        size_t max)
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t lanes = native_simd<uint64_t>::size;
    static constexpr ptrdiff_t word_size = 64;
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    const size_t len2 = s2.size();
    const ptrdiff_t n = static_cast<ptrdiff_t>(len2);

    /* union of the diagonals [lo, hi] (column - row) of all lanes, which can be part of a path with at most
     * max edits. Widened by one diagonal like in damerau_levenshtein_bitparallel_block. */
    ptrdiff_t band_lo = 0;
    ptrdiff_t band_hi = 0;
    bool any_active = false;
    bool active[lanes];

    for (size_t j = 0; j < lanes; ++j) {
        size_t m = lens1[j];
        active[j] = false;
        if (m == 0) {
            dists[j] = (len2 <= max) ? len2 : max + 1;
            continue;
        }

        dists[j] = max + 1;
        size_t k = std::min(max, std::max(m, len2));
        if (abs_diff(m, len2) > k) continue;

        active[j] = true;
        ptrdiff_t delta = n - static_cast<ptrdiff_t>(m);
        ptrdiff_t half = static_cast<ptrdiff_t>((k - abs_diff(m, len2)) / 2);
        ptrdiff_t lo = std::min<ptrdiff_t>(0, delta) - half - 1;
        ptrdiff_t hi = std::max<ptrdiff_t>(0, delta) + half + 1;
        band_lo = any_active ? std::min(band_lo, lo) : lo;
        band_hi = any_active ? std::max(band_hi, hi) : hi;
        any_active = true;
    }

    if (!any_active) return;

    /* blocks which are not part of the band yet are still in their initial state */
    const size_t state_size = checked_mul(words, lanes);
    std::vector<uint64_t> VP(state_size, ~UINT64_C(0));
    std::vector<uint64_t> VN(state_size, 0);
    std::vector<uint64_t> PMs(state_size, 0);
    std::vector<uint64_t> TXs(state_size, 0);
    std::vector<uint64_t> TXIs(state_size, 0);

    /* T is the score D[64 * first_block][column] of the row above the first block of the band */
    std::array<uint64_t, lanes> T;
    T.fill(0);
    size_t first_block = 0;

    const native_simd<uint64_t> zero(static_cast<uint64_t>(0));
    const native_simd<uint64_t> one(static_cast<uint64_t>(1));

    /* carry of a + b = sum (bitwise, no unsigned 64 bit compare required) */
    auto carry_of = [](const native_simd<uint64_t>& a, const native_simd<uint64_t>& b,
                       const native_simd<uint64_t>& sum) {
        return ((a & b) | andnot(a | b, sum)) >> 63;
    };

    auto iter_s2 = s2.begin();
    for (ptrdiff_t col = 1; col <= n; ++col, ++iter_s2) {
        /* band in bit indices (row - 1) */
        ptrdiff_t first_bit = col - band_hi - 1;
        ptrdiff_t last_bit = col - band_lo - 1;
        size_t new_first = first_bit > 0 ? static_cast<size_t>(first_bit / word_size) : 0;
        size_t last_block = std::min(words - 1, static_cast<size_t>(last_bit / word_size));

        /* the band left the matrix, so the distance is larger than max for all lanes */
        if (new_first >= words) return;

        /* the blocks above the band do not change anymore. Move their score into T */
        for (; first_block < new_first; ++first_block) {
            auto vp = popcount(native_simd<uint64_t>(&VP[first_block * lanes]));
            auto vn = popcount(native_simd<uint64_t>(&VN[first_block * lanes]));
            for (size_t j = 0; j < lanes; ++j)
                T[j] += static_cast<uint64_t>(vp[j]) - static_cast<uint64_t>(vn[j]);
        }
        for (size_t j = 0; j < lanes; ++j)
            T[j] += 1;

        native_simd<uint64_t> HP_carry = one;
        native_simd<uint64_t> HN_carry(zero);
        native_simd<uint64_t> add_carry(zero);
        native_simd<uint64_t> shift_carry_pm(zero);
        native_simd<uint64_t> shift_carry_txi(zero);

        const uint64_t* PM_row = nullptr;
        RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) PM_row = PM.get_row(word_offset, *iter_s2);
        auto get_PM_block = [&](size_t block) {
            return extended_ascii_only ? PM_row + block * lanes
                                       : PM.get_row(word_offset + block * lanes, *iter_s2);
        };

        native_simd<uint64_t> PM_j(get_PM_block(first_block));
        for (size_t block = first_block; block <= last_block; ++block) {
            /* the top bit of TXI depends on the next block */
            native_simd<uint64_t> PM_next(zero);
            if (block + 1 < words) PM_next = native_simd<uint64_t>(get_PM_block(block + 1));

            native_simd<uint64_t> VP_b(&VP[block * lanes]);
            native_simd<uint64_t> VN_b(&VN[block * lanes]);
            native_simd<uint64_t> PM_old(&PMs[block * lanes]);
            native_simd<uint64_t> TX_old(&TXs[block * lanes]);
            native_simd<uint64_t> TXI_old(&TXIs[block * lanes]);

            /* transposition with deletions in between: carry of an addition through VP */
            native_simd<uint64_t> pm_tx = andnot(PM_j, TX_old);
            native_simd<uint64_t> pm_shifted = (pm_tx << 1) | shift_carry_pm;
            shift_carry_pm = pm_tx >> 63;
            native_simd<uint64_t> add_b = andnot(VP_b, PM_old | PM_j);
            native_simd<uint64_t> sum1 = pm_shifted + add_b;
            native_simd<uint64_t> sum2 = sum1 + add_carry;
            add_carry = carry_of(pm_shifted, add_b, sum1) | carry_of(sum1, add_carry, sum2);
            native_simd<uint64_t> TXD = PM_old & sum2;

            /* transposition with insertions in between */
            native_simd<uint64_t> txi_pm = TXI_old & PM_j;
            native_simd<uint64_t> txi_shifted = (txi_pm << 1) | shift_carry_txi;
            shift_carry_txi = txi_pm >> 63;
            native_simd<uint64_t> TX = TXD | txi_shifted;

            native_simd<uint64_t> X = PM_j | HN_carry | TX;
            native_simd<uint64_t> D0 = (((X & VP_b) + VP_b) ^ VP_b) | X | VN_b;
            native_simd<uint64_t> HP = VN_b | ~(D0 | VP_b);
            native_simd<uint64_t> HN = D0 & VP_b;

            (andnot((PM_j >> 1) | (PM_next << 63), TX) | (TXI_old & HP)).storeu(&TXIs[block * lanes]);
            TX.storeu(&TXs[block * lanes]);
            PM_j.storeu(&PMs[block * lanes]);

            native_simd<uint64_t> HP_carry_next = HP >> 63;
            native_simd<uint64_t> HN_carry_next = HN >> 63;
            HP = (HP << 1) | HP_carry;
            HN = (HN << 1) | HN_carry;
            HP_carry = HP_carry_next;
            HN_carry = HN_carry_next;

            (HN | ~(D0 | HP)).storeu(&VP[block * lanes]);
            (HP & D0).storeu(&VN[block * lanes]);

            PM_j = PM_next;
        }
    }

    for (size_t j = 0; j < lanes; ++j) {
        size_t m = lens1[j];
        if (!active[j]) continue;

        uint64_t dist = T[j];
        for (size_t block = first_block; block < words; ++block) {
            size_t bits = (m > block * 64) ? std::min<size_t>(64, m - block * 64) : 0;
            if (bits == 0) break;
            uint64_t mask = (bits == 64) ? ~UINT64_C(0) : ((UINT64_C(1) << bits) - 1);
            dist += popcount(VP[block * lanes + j] & mask);
            dist -= popcount(VN[block * lanes + j] & mask);
        }
        dists[j] = (dist <= max) ? static_cast<size_t>(dist) : max + 1;
    }
}
#endif

/*
 * Blockwise version of damerau_levenshtein_bitparallel_word for longer strings.
 *
 * Blocks of one column are processed from the lowest to the highest row. Besides the horizontal delta
 * (as in the blockwise algorithm of Myers) the following is passed on to the next block:
 *  - the carry of the addition that finds the end of a transposition with deletions in between
 *    (it can travel through any number of blocks)
 *  - the bits shifted out of (PM_j & ~TX) << 1 and (TXI & PM_j) << 1
 * The horizontal delta only modifies the match vector used for D0, the transposition vectors always use
 * the real match vector.
 *
 * Only blocks containing a cell of a diagonal band are calculated. Cells outside of it can not be part of an
 * alignment with cost <= max, so ignoring them (carries, transposition candidates, vertical deltas) only
 * increases cells outside of the band. A block entering the band starts with vertical delta +1 in every row
 * and no transposition candidates. This is no valid matrix column, so the transposition vector is treated
 * like a match when propagating zero diagonal deltas (see PM_m).
 *
 * Returns the distance, or a value > max if the distance is larger than max.
 */
template <typename InputIt2>
size_t damerau_levenshtein_bitparallel_block(const BlockPatternMatchVector& PM, size_t len1,
                                             const Range<InputIt2>& s2,
                                             size_t max = std::numeric_limits<size_t>::max())
{
    assert(len1 != 0);

    struct Row {
        uint64_t VP;
        uint64_t VN;
        uint64_t PM_old;
        uint64_t TX;
        uint64_t TXI;

        Row() : VP(~UINT64_C(0)), VN(0), PM_old(0), TX(0), TXI(0)
        {}
    };

    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    const size_t len2 = s2.size();
    if (max < abs_diff(len1, len2)) return max + 1;

    const size_t word_size = 64;
    const size_t words = PM.size();
    const unsigned last_shift = static_cast<unsigned>((len1 - 1) % word_size);

    /* diagonal band (cell (i, j), 1-based, is on diagonal j - i), widened by one diagonal since transposition
     * candidates lie one diagonal further out */
    const ptrdiff_t delta = static_cast<ptrdiff_t>(len2) - static_cast<ptrdiff_t>(len1);
    const ptrdiff_t abs_delta = delta < 0 ? -delta : delta;
    const ptrdiff_t band_max = static_cast<ptrdiff_t>(std::min(max, std::max(len1, len2)));
    const ptrdiff_t slack = (band_max - abs_delta) / 2;
    const ptrdiff_t diag_lo = std::min<ptrdiff_t>(0, delta) - slack - 1;
    const ptrdiff_t diag_hi = std::max<ptrdiff_t>(0, delta) + slack + 1;

    /* first / last block containing a cell of the band in column j (1-based) */
    auto band_first_block = [&](ptrdiff_t j) {
        ptrdiff_t row = std::max<ptrdiff_t>(1, j - diag_hi);
        return static_cast<size_t>(row - 1) / word_size;
    };
    auto band_last_block = [&](ptrdiff_t j) {
        ptrdiff_t row = std::min<ptrdiff_t>(static_cast<ptrdiff_t>(len1), j - diag_lo);
        return static_cast<size_t>(row - 1) / word_size;
    };

    std::vector<Row> vecs(words);
    /* score in the last row of each block */
    std::vector<size_t> scores(words);
    for (size_t i = 0; i + 1 < words; ++i)
        scores[i] = (i + 1) * word_size;
    scores[words - 1] = len1;

    size_t first_block = 0;
    size_t last_block = band_last_block(1);

    size_t col = 0;
    for (const auto& ch : s2) {
        /* blocks entering the band start with vertical delta +1 */
        {
            const size_t target = band_last_block(static_cast<ptrdiff_t>(col) + 1);
            while (last_block < target) {
                ++last_block;
                vecs[last_block] = Row();
                size_t chars_in_block = (last_block + 1 == words) ? ((len1 - 1) % word_size + 1) : word_size;
                scores[last_block] = scores[last_block - 1] + chars_in_block;
            }
            first_block = band_first_block(static_cast<ptrdiff_t>(col) + 1);
        }

        uint64_t HP_carry = 1;
        uint64_t HN_carry = 0;
        uint64_t add_carry = 0;
        uint64_t shift_carry_pm = 0;
        uint64_t shift_carry_txi = 0;

        auto advance_block = [&](size_t word, uint64_t PM_j, uint64_t PM_next) {
            Row& r = vecs[word];
            const unsigned out_shift = (word + 1 == words) ? last_shift : 63;

            const uint64_t pm_tx = PM_j & ~r.TX;
            const uint64_t pm_shifted = (pm_tx << 1) | shift_carry_pm;
            shift_carry_pm = pm_tx >> 63;
            uint64_t TXD = r.PM_old & addc64(pm_shifted, r.VP & ~(r.PM_old | PM_j), add_carry, &add_carry);

            const uint64_t txi_pm = r.TXI & PM_j;
            const uint64_t txi_shifted = (txi_pm << 1) | shift_carry_txi;
            shift_carry_txi = txi_pm >> 63;
            const uint64_t TX = TXD | txi_shifted;

            /* a negative horizontal delta acts like a match in the lowest row. A transposition acts like a
             * match as well, so its zero diagonal delta is propagated along following +1 vertical deltas
             * (only needed for blocks entering the band late, not in a real column) */
            const uint64_t PM_m = PM_j | HN_carry | TX;
            const uint64_t D0 = (((PM_m & r.VP) + r.VP) ^ r.VP) | PM_m | r.VN;
            uint64_t HP = r.VN | ~(D0 | r.VP);
            uint64_t HN = r.VP & D0;

            r.TXI = ((((PM_j >> 1) | (PM_next << 63))) & ~TX) | (r.TXI & HP);

            const uint64_t HP_out = (HP >> out_shift) & 1;
            const uint64_t HN_out = (HN >> out_shift) & 1;
            scores[word] += static_cast<size_t>(HP_out);
            scores[word] -= static_cast<size_t>(HN_out);

            HP = (HP << 1) | HP_carry;
            HN = (HN << 1) | HN_carry;
            r.VP = HN | ~(D0 | HP);
            r.VN = HP & D0;
            r.PM_old = PM_j;
            r.TX = TX;

            HP_carry = HP_out;
            HN_carry = HN_out;
        };

        /* PM_row[0] is the match vector of the current word. A row covers all words for 1 byte characters and
         * one group of words otherwise, so the lookup is only needed once per group and the vector of the
         * next word is reused in the next iteration. PM_next feeds the top bit of TXI. */
        const uint64_t* PM_row = PM.get_row(first_block, ch);
        uint64_t PM_j = PM_row[0];
        for (size_t word = first_block; word <= last_block; ++word) {
            uint64_t PM_next = 0;
            if (word + 1 < words) {
                if (extended_ascii_only || (word + 1) % BlockPatternMatchVector::group_size != 0)
                    ++PM_row;
                else
                    PM_row = PM.get_row(word + 1, ch);
                PM_next = PM_row[0];
            }
            advance_block(word, PM_j, PM_next);
            PM_j = PM_next;
        }

        ++col;
    }

    if (last_block + 1 != words) return max + 1;

    size_t dist = scores[words - 1];
    return (dist <= max) ? dist : max + 1;
}

template <typename InputIt1, typename InputIt2>
size_t damerau_levenshtein_bitparallel(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                       size_t max = std::numeric_limits<size_t>::max())
{
    if (s1.size() <= 64) return damerau_levenshtein_bitparallel_word(PatternMatchVector(s1), s1.size(), s2);

    return damerau_levenshtein_bitparallel_block(BlockPatternMatchVector(s1), s1.size(), s2, max);
}

template <typename InputIt1, typename InputIt2>
size_t damerau_levenshtein_distance(Range<InputIt1> s1, Range<InputIt2> s2, size_t max)
{
    size_t min_edits = abs_diff(s1.size(), s2.size());
    if (min_edits > max) return max + 1;

    /* common affix does not effect Levenshtein distance */
    remove_common_affix(s1, s2);

    if (s1.empty() || s2.empty()) {
        size_t dist = std::max(s1.size(), s2.size());
        return (dist <= max) ? dist : max + 1;
    }

    size_t dist = (s1.size() <= s2.size()) ? damerau_levenshtein_bitparallel(s1, s2, max)
                                           : damerau_levenshtein_bitparallel(s2, s1, max);
    return (dist <= max) ? dist : max + 1;
}

template <typename InputIt1, typename InputIt2>
size_t damerau_levenshtein_distance(const BlockPatternMatchVector& PM, Range<InputIt1> s1, Range<InputIt2> s2,
                                    size_t max)
{
    size_t min_edits = abs_diff(s1.size(), s2.size());
    if (min_edits > max) return max + 1;

    if (s1.empty() || s2.empty()) {
        size_t dist = std::max(s1.size(), s2.size());
        return (dist <= max) ? dist : max + 1;
    }

    const size_t blocks1 = ceil_div(s1.size(), 64);
    const size_t blocks2 = ceil_div(s2.size(), 64);
    if (2 * blocks2 * s1.size() < blocks1 * s2.size()) return damerau_levenshtein_distance(s1, s2, max);

    size_t dist = (s1.size() <= 64) ? damerau_levenshtein_bitparallel_word(PM, s1.size(), s2)
                                    : damerau_levenshtein_bitparallel_block(PM, s1.size(), s2, max);
    return (dist <= max) ? dist : max + 1;
}

/*
 * Optimal alignment based on the paper
 * "Linear space string correction algorithm using the Damerau-Levenshtein distance"
 * (LS_TRACE2) from Chunchun Zhao and Sahni. It is a Hirschberg style divide and conquer, which splits
 * s2 in the middle and needs O(len1) memory. Transpositions crossing the middle are handled separately,
 * since they connect a character before and a character after the split. A crossing transposition has
 * either
 *  - adjacent characters in s2 (so it crosses between s2[mid - 1] and s2[mid]), or
 *  - adjacent characters in s1, the first one aligned to the first occurrence of its character in
 *    s2[mid:], the second one to the last occurrence of its character in s2[:mid]
 * so only the DP values stored for these two cases are required.
 */
struct DLTracePass {
    /* H[i] = DL(s1[:i], s2[:n]), Hprev[i] = DL(s1[:i], s2[:n - 1]) */
    std::vector<int64_t> H;
    std::vector<int64_t> Hprev;
    /* for every s1[j - 1]: FR[j] = DL(s2[:v], s1[:j - 2]) and V[j] = v, where v is the last index in s2
     * with s2[v] == s1[j - 1]. V[j] is -1 when there is none */
    std::vector<int64_t> FR;
    std::vector<int64_t> V;
};

/* s2 has to contain at least one character */
template <typename InputIt1, typename InputIt2>
void damerau_levenshtein_trace_pass(DLTracePass& out, const Range<InputIt1>& s1, const Range<InputIt2>& s2)
{
    const int64_t len1 = static_cast<int64_t>(s1.size());
    const int64_t len2 = static_cast<int64_t>(s2.size());
    const int64_t maxVal = len1 + len2 + 2;
    const size_t size = checked_add(s1.size(), 2);

    std::vector<int64_t> buffer(checked_mul(3, size), maxVal);
    int64_t* R2 = buffer.data() + 1;
    int64_t* R1 = R2 + size;
    int64_t* R = R1 + size;
    std::iota(R, R + len1 + 1, int64_t(0));

    std::vector<int64_t> FR_buf(size, maxVal);
    int64_t* FR = FR_buf.data() + 1;
    out.V.assign(s1.size() + 1, -1);
    int64_t* V = out.V.data();

    HybridGrowingHashmap<uint64_t, RowId<int64_t>> last_row_id;

    auto iter_s2 = s2.begin();
    for (int64_t i = 1; i <= len2; i++) {
        int64_t* tmp = R2;
        R2 = R1;
        R1 = R;
        R = tmp;

        R[0] = i;
        int64_t last_col_id = -1;
        int64_t T = maxVal;

        auto iter_s1 = s1.begin();
        for (int64_t j = 1; j <= len1; j++) {
            int64_t temp = std::min({R1[j - 1] + (!char_equal(*iter_s1, *iter_s2)), R[j - 1] + 1, R1[j] + 1});

            if (char_equal(*iter_s1, *iter_s2)) {
                last_col_id = j;
                FR[j] = R1[j - 2];
                V[j] = i - 1;
                T = R2[j - 1];
            }
            else {
                int64_t k = last_row_id.get(*iter_s1).val;
                int64_t l = last_col_id;

                if ((j - l) == 1)
                    temp = std::min(temp, FR[j] + (i - k));
                else if ((i - k) == 1)
                    temp = std::min(temp, T + (j - l));
            }

            R[j] = std::min(temp, maxVal);
            iter_s1++;
        }
        last_row_id[*iter_s2].val = i;
        iter_s2++;
    }

    out.H.assign(R, R + len1 + 1);
    out.Hprev.assign(R1, R1 + len1 + 1);
    out.FR.assign(FR, FR + len1 + 1);
}

struct DLTraceSplit {
    size_t best_i = 0;
    bool crossing = false;
    int64_t cu1 = 0, cu2 = 0, cv1 = 0, cv2 = 0;
};

template <typename InputIt1, typename InputIt2>
DLTraceSplit damerau_levenshtein_trace_split(Range<InputIt1> s1, Range<InputIt2> s2)
{
    const size_t mid = s2.size() / 2;
    const int64_t m = static_cast<int64_t>(s1.size());
    const int64_t n = static_cast<int64_t>(s2.size());
    const int64_t imid = static_cast<int64_t>(mid);
    DLTraceSplit res;

    DLTracePass fwd;
    DLTracePass bwd;
    damerau_levenshtein_trace_pass(fwd, s1, s2.subseq(0, mid));
    damerau_levenshtein_trace_pass(bwd, s1.reversed(), s2.subseq(mid).reversed());

    /* no crossing transposition: cut s1 at i */
    int64_t best_cost = std::numeric_limits<int64_t>::max();
    for (int64_t i = 0; i <= m; ++i) {
        int64_t cost = fwd.H[static_cast<size_t>(i)] + bwd.H[static_cast<size_t>(m - i)];
        if (cost < best_cost) {
            best_cost = cost;
            res.best_i = static_cast<size_t>(i);
        }
    }

    /* crossing transposition of s1[u1], s1[u2] with s2[v1], s2[v2] (v2 < mid <= v1) */
    int64_t cc_cost = best_cost;

    /* adjacent in s2: v2 = mid - 1, v1 = mid */
    if (!char_equal(s2[mid - 1], s2[mid])) {
        int64_t best_prefix = std::numeric_limits<int64_t>::max();
        int64_t best_u1 = 0;
        for (int64_t u2 = 1; u2 < m; ++u2) {
            int64_t u1 = u2 - 1;
            if (char_equal(s1[static_cast<size_t>(u1)], s2[mid])) {
                int64_t cand = fwd.Hprev[static_cast<size_t>(u1)] - u1;
                if (cand < best_prefix) {
                    best_prefix = cand;
                    best_u1 = u1;
                }
            }
            if (char_equal(s1[static_cast<size_t>(u2)], s2[mid - 1]) &&
                best_prefix != std::numeric_limits<int64_t>::max())
            {
                int64_t cost = best_prefix + u2 + bwd.Hprev[static_cast<size_t>(m - (u2 + 1))];
                if (cost < cc_cost) {
                    cc_cost = cost;
                    res.crossing = true;
                    res.cu1 = best_u1;
                    res.cu2 = u2;
                    res.cv2 = imid - 1;
                    res.cv1 = imid;
                }
            }
        }
    }

    /* adjacent in s1 */
    for (int64_t u1 = 0; u1 + 1 < m; ++u1) {
        int64_t u2 = u1 + 1;
        if (char_equal(s1[static_cast<size_t>(u1)], s1[static_cast<size_t>(u2)])) continue;
        int64_t v2 = fwd.V[static_cast<size_t>(u2 + 1)];
        int64_t vr = bwd.V[static_cast<size_t>(m - u1)];
        if (v2 < 0 || vr < 0) continue;
        int64_t v1 = n - 1 - vr;
        int64_t cost = fwd.FR[static_cast<size_t>(u2 + 1)] + bwd.FR[static_cast<size_t>(m - u1)] + (v1 - v2);
        if (cost < cc_cost) {
            cc_cost = cost;
            res.crossing = true;
            res.cu1 = u1;
            res.cu2 = u2;
            res.cv1 = v1;
            res.cv2 = v2;
        }
    }

    return res;
}

template <typename InputIt1, typename InputIt2>
void damerau_levenshtein_trace(Editops& ops, Range<InputIt1> s1, Range<InputIt2> s2, size_t src_pos,
                               size_t dest_pos)
{
    /* prefix and suffix are no-ops, which do not need to be added to the editops */
    StringAffix affix = remove_common_affix(s1, s2);
    src_pos += affix.prefix_len;
    dest_pos += affix.prefix_len;

    const size_t len1 = s1.size();
    const size_t len2 = s2.size();

    if (len1 == 0) {
        for (size_t q = 0; q < len2; ++q)
            ops.push_back({EditType::Insert, src_pos, dest_pos + q});
        return;
    }
    if (len2 == 0) {
        for (size_t q = 0; q < len1; ++q)
            ops.push_back({EditType::Delete, src_pos + q, dest_pos});
        return;
    }

    /* a transposition requires two characters in both strings, so this is a Levenshtein alignment that
     * keeps the first matching character */
    if (len1 == 1) {
        size_t p = 0;
        while (p < len2 && !char_equal(s2[p], s1[0]))
            ++p;
        bool found = p < len2;
        if (!found) {
            ops.push_back({EditType::Replace, src_pos, dest_pos});
            p = 0;
        }
        for (size_t q = 0; q < len2; ++q) {
            if (q == p) continue;
            ops.push_back({EditType::Insert, (q < p) ? src_pos : src_pos + 1, dest_pos + q});
        }
        return;
    }
    if (len2 == 1) {
        size_t p = 0;
        while (p < len1 && !char_equal(s1[p], s2[0]))
            ++p;
        bool found = p < len1;
        if (!found) {
            ops.push_back({EditType::Replace, src_pos, dest_pos});
            p = 0;
        }
        for (size_t q = 0; q < len1; ++q) {
            if (q == p) continue;
            ops.push_back({EditType::Delete, src_pos + q, (q < p) ? dest_pos : dest_pos + 1});
        }
        return;
    }

    const size_t mid = len2 / 2;

    const DLTraceSplit split = damerau_levenshtein_trace_split(s1, s2);

    if (!split.crossing) {
        size_t i = split.best_i;
        damerau_levenshtein_trace(ops, s1.subseq(0, i), s2.subseq(0, mid), src_pos, dest_pos);
        damerau_levenshtein_trace(ops, s1.subseq(i), s2.subseq(mid), src_pos + i, dest_pos + mid);
        return;
    }

    size_t u1 = static_cast<size_t>(split.cu1);
    size_t u2 = static_cast<size_t>(split.cu2);
    size_t v1 = static_cast<size_t>(split.cv1);
    size_t v2 = static_cast<size_t>(split.cv2);
    damerau_levenshtein_trace(ops, s1.subseq(0, u1), s2.subseq(0, v2), src_pos, dest_pos);

    ops.push_back({EditType::Transpose, src_pos + u1, dest_pos + v2, src_pos + u2, dest_pos + v1});
    /* characters between the transposed ones are deleted / inserted */
    for (size_t q = u1 + 1; q < u2; ++q)
        ops.push_back({EditType::Delete, src_pos + q, dest_pos + v2 + 1});
    for (size_t q = v2 + 1; q < v1; ++q)
        ops.push_back({EditType::Insert, src_pos + u2, dest_pos + q});

    damerau_levenshtein_trace(ops, s1.subseq(u2 + 1), s2.subseq(v1 + 1), src_pos + u2 + 1, dest_pos + v1 + 1);
}

template <typename InputIt1, typename InputIt2>
Editops damerau_levenshtein_editops(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
{
    Editops ops;
    damerau_levenshtein_trace(ops, s1, s2, 0, 0);
    ops.set_src_len(s1.size());
    ops.set_dest_len(s2.size());
    return ops;
}

class DamerauLevenshtein
    : public DistanceBase<DamerauLevenshtein, size_t, 0, std::numeric_limits<int64_t>::max()> {
    friend DistanceBase<DamerauLevenshtein, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend NormalizedMetricBase<DamerauLevenshtein>;

    template <typename InputIt1, typename InputIt2>
    static size_t maximum(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
    {
        return std::max(s1.size(), s2.size());
    }

    template <typename InputIt1, typename InputIt2>
    static size_t _distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff, size_t)
    {
        return damerau_levenshtein_distance(s1, s2, score_cutoff);
    }
};

} // namespace detail
} // namespace rapidfuzz