
/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"
#include <cstdint>

namespace rapidfuzz {
namespace detail {

struct OSAVecs {
    uint64_t VP;
    uint64_t VN;
};

/**
 * @brief vertical delta vectors of a single row of the OSA matrix, restricted to the blocks that are
 *        inside of the Ukkonen band
 */
struct OSABitRow {
    size_t first_block = 0;
    size_t last_block = 0;
    /* score of the cell directly above the first bit of first_block */
    size_t prev_score = 0;
    /* vectors of the blocks first_block ... last_block */
    std::vector<OSAVecs> vecs;
};

template <bool RecordMatrix, bool RecordBitRow>
struct OSAResult;

/* VP / VN of every row, which allows recovering the alignment */
template <>
struct OSAResult<true, false> {
    ShiftedBitMatrix<uint64_t> VP;
    ShiftedBitMatrix<uint64_t> VN;

    size_t dist;
};

/* VP / VN of a single row and the row before it. Both are required to find the middle of an alignment,
 * since a transposition can jump over a row */
template <>
struct OSAResult<false, true> {
    OSABitRow row;
    OSABitRow prev_row;

    size_t dist;
};

template <>
struct OSAResult<false, false> {
    size_t dist;
};

template <bool RecordMatrix, bool RecordBitRow>
OSAResult<true, false>& getOSAMatrixRef(OSAResult<RecordMatrix, RecordBitRow>& res)
{
#if RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE
    return res;
#else
    // this is a hack since the compiler doesn't know early enough that
    // this is never called when the types differ.
    // On C++17 this properly uses if constexpr
    assert(RecordMatrix);
    return reinterpret_cast<OSAResult<true, false>&>(res);
#endif
}

template <bool RecordMatrix, bool RecordBitRow>
OSAResult<false, true>& getOSABitRowRef(OSAResult<RecordMatrix, RecordBitRow>& res)
{
#if RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE
    return res;
#else
    assert(RecordBitRow);
    return reinterpret_cast<OSAResult<false, true>&>(res);
#endif
}

/**
 * @brief Bitparallel implementation of the OSA distance.
 *
 * This implementation requires the first string to have a length <= 64.
 * The algorithm used is described @cite hyrro_2002 and has a time complexity
 * of O(N). Comments and variable names in the implementation follow the
 * paper. This implementation is used internally when the strings are short enough
 *
 * @tparam CharT1 This is the char type of the first sentence
 * @tparam CharT2 This is the char type of the second sentence
 *
 * @param s1
 *   string to compare with s2 (for type info check Template parameters above)
 * @param s2
 *   string to compare with s1 (for type info check Template parameters above)
 *
 * @return returns the OSA distance between s1 and s2
 */
template <bool RecordMatrix, typename PM_Vec, typename InputIt2>
auto osa_hyrroe2003(const PM_Vec& PM, size_t len1, const Range<InputIt2>& s2,
                    size_t max = std::numeric_limits<size_t>::max()) -> OSAResult<RecordMatrix, false>
{
    /* VP is set to 1^m. Shifting by bitwidth would be undefined behavior */
    uint64_t VP = ~UINT64_C(0);
    uint64_t VN = 0;
    uint64_t D0 = 0;
    uint64_t PM_j_old = 0;
    assert(len1 != 0);

    OSAResult<RecordMatrix, false> res;
    res.dist = len1;
    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getOSAMatrixRef(res);
        res_.VP = ShiftedBitMatrix<uint64_t>(s2.size(), 1, ~UINT64_C(0));
        res_.VN = ShiftedBitMatrix<uint64_t>(s2.size(), 1, 0);
    }

    /* mask used when computing D[m,j] in the paper 10^(m-1) */
    uint64_t mask = UINT64_C(1) << (len1 - 1);

    /* Searching */
    size_t i = 0;
    for (const auto& ch : s2) {
        /* Step 1: Computing D0 */
        uint64_t PM_j = PM.get(0, ch);
        uint64_t TR = (((~D0) & PM_j) << 1) & PM_j_old;
        D0 = (((PM_j & VP) + VP) ^ VP) | PM_j | VN;
        D0 = D0 | TR;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        res.dist += bool(HP & mask);
        res.dist -= bool(HN & mask);

        /* Step 4: Computing Vp and VN */
        HP = (HP << 1) | 1;
        HN = (HN << 1);

        VP = HN | ~(D0 | HP);
        VN = HP & D0;
        PM_j_old = PM_j;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getOSAMatrixRef(res);
            res_.VP[i][0] = VP;
            res_.VN[i][0] = VN;
        }
        ++i;
    }

    if (res.dist > max) res.dist = max + 1;

    return res;
}

#ifdef RAPIDFUZZ_SIMD
template <typename VecType, typename InputIt, int _lto_hack = RAPIDFUZZ_LTO_HACK>
void osa_hyrroe2003_simd(MutableRange<size_t> scores, const detail::BlockPatternMatchVector& block,
                         const std::vector<size_t>& s1_lengths, const Range<InputIt>& s2,
                         size_t score_cutoff) noexcept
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
        native_simd<VecType> D0(VecType(0));
        native_simd<VecType> PM_j_old(VecType(0));

        alignas(alignment) std::array<VecType, vec_width> currDist_;
        unroll<size_t, vec_width>(
            [&](size_t i) { currDist_[i] = static_cast<VecType>(s1_lengths[result_index + i]); });
        native_simd<VecType> currDist(currDist_.data());
        /* mask used when computing D[m,j] in the paper 10^(m-1) */
        alignas(alignment) std::array<VecType, vec_width> mask_;
        unroll<size_t, vec_width>([&](size_t i) {
            if (s1_lengths[result_index + i] == 0)
                mask_[i] = 0;
            else
                mask_[i] = static_cast<VecType>(UINT64_C(1) << (s1_lengths[result_index + i] - 1));
        });
        native_simd<VecType> mask(mask_.data());

        for (const auto& ch : s2) {
            /* Step 1: Computing D0 */
            native_simd<VecType> PM_j(block.get_row(cur_vec, ch));
            auto TR = (andnot(PM_j, D0) << 1) & PM_j_old;
            D0 = (((PM_j & VP) + VP) ^ VP) | PM_j | VN;
            D0 = D0 | TR;

            /* Step 2: Computing HP and HN */
            auto HP = VN | ~(D0 | VP);
            auto HN = D0 & VP;

            /* Step 3: Computing the value D[m,j] */
            currDist += andnot(one, (HP & mask) == zero);
            currDist -= andnot(one, (HN & mask) == zero);

            /* Step 4: Computing Vp and VN */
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
            size_t len1 = s1_lengths[result_index];
            size_t min_dist = abs_diff(len1, s2.size());
            size_t score = len1 ? min_dist + static_cast<size_t>(static_cast<VecType>(
                                                 distances[i] - static_cast<VecType>(min_dist)))
                                : s2.size();
            scores[result_index] = (score <= score_cutoff) ? score : score_cutoff + 1;
            result_index++;
        }
    }
}

/**
 * @brief OSA small band algorithm (see osa_hyrroe2003_small_band) for a group of
 * native_simd<uint64_t>::size strings. The band (2 * max + 1 <= 63 diagonals) fits into a single word per
 * string and the window of the band moves along s2 identically for all lanes. Only the tracking of the
 * score in the last row depends on the length of the string of a lane.
 *
 * Requires max <= 31 and len1 > max for all active lanes.
 */
template <typename InputIt2>
void osa_simd_small_band(size_t* dists, const BlockPatternMatchVector& PM, size_t word_offset,
                                 size_t words, const size_t* lens1, const bool* active,
                                 const Range<InputIt2>& s2, size_t max)
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t lanes = native_simd<uint64_t>::size;
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    const size_t n = s2.size();

    /* the lanes use the diagonal to track the score until column len1 - max and the last row afterwards */
    std::array<uint64_t, lanes> switch_col_, break_score_, failed_;
    size_t min_switch_col = n;
    for (size_t j = 0; j < lanes; ++j) {
        if (active[j]) {
            switch_col_[j] = lens1[j] - max;
            break_score_[j] = 2 * max + n - lens1[j];
            failed_[j] = 0;
            min_switch_col = std::min<size_t>(min_switch_col, switch_col_[j]);
        }
        else {
            switch_col_[j] = 0;
            break_score_[j] = 0;
            failed_[j] = ~UINT64_C(0);
        }
    }

    const native_simd<uint64_t> switch_col(switch_col_.data());
    const native_simd<uint64_t> break_score(break_score_.data());
    native_simd<uint64_t> failed(failed_.data());
    native_simd<uint64_t> horizontal_mask(static_cast<uint64_t>(0));
    const native_simd<uint64_t> zero(static_cast<uint64_t>(0));
    const native_simd<uint64_t> horizontal_start(UINT64_C(1) << 62);
    const native_simd<uint64_t> max_v(static_cast<uint64_t>(max));

    native_simd<uint64_t> VP(~UINT64_C(0) << (64 - max - 1));
    native_simd<uint64_t> VN(zero);
    /* D0 and PM of the previous row (in the frame of the previous row) */
    native_simd<uint64_t> D0_old(zero);
    native_simd<uint64_t> PM_old(zero);

    struct Column {
        native_simd<uint64_t> D0, HP, HN;
    };

    auto column = [&](size_t i) -> Column {
        const auto ch = s2[i];
        ptrdiff_t start_pos = static_cast<ptrdiff_t>(max) + 1 - 64 + static_cast<ptrdiff_t>(i);

        /* Step 1: Computing D0 */
        native_simd<uint64_t> X(zero);
        if (start_pos < 0) {
            const uint64_t* PM_block = PM.get_row(word_offset, ch);
            X = native_simd<uint64_t>(PM_block) << static_cast<int>(-start_pos);
        }
        else {
            size_t word = static_cast<size_t>(start_pos) / 64;
            int word_pos = static_cast<int>(static_cast<size_t>(start_pos) % 64);

            if (word < words) {
                const uint64_t* PM_row = nullptr;
                RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) PM_row = PM.get_row(word_offset, ch);

                const uint64_t* PM_block =
                    extended_ascii_only ? PM_row + word * lanes : PM.get_row(word_offset + word * lanes, ch);
                X = native_simd<uint64_t>(PM_block) >> word_pos;

                if (word + 1 < words && word_pos != 0) {
                    const uint64_t* PM_block2 = extended_ascii_only
                                                    ? PM_row + (word + 1) * lanes
                                                    : PM.get_row(word_offset + (word + 1) * lanes, ch);
                    X |= native_simd<uint64_t>(PM_block2) << (64 - word_pos);
                }
            }
        }
        /* transposition: the previous row is shifted by one bit relative to the current one */
        native_simd<uint64_t> TR = andnot(X << 1, D0_old) & (PM_old >> 1);

        native_simd<uint64_t> D0 = (((X & VP) + VP) ^ VP) | X | VN | TR;

        /* Step 2: Computing HP and HN */
        native_simd<uint64_t> HP = VN | ~(D0 | VP);
        native_simd<uint64_t> HN = D0 & VP;

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;
        D0_old = D0;
        PM_old = X;
        return {D0, HP, HN};
    };

    auto all_failed = [&]() {
        std::array<uint64_t, lanes> failed_arr;
        failed.storeu(failed_arr.data());
        bool all = true;
        for (size_t j = 0; j < lanes; ++j)
            all &= failed_arr[j] != 0;
        return all;
    };

    /* Phase 1: all lanes track the diagonal. The score of a lane is max + i - (number of columns, where
     * the top bit of D0 is set). It never decreases in this phase, so it is enough to check it every few
     * columns. */
    size_t i = 0;
    const size_t phase1_end = std::min(min_switch_col, n);
    native_simd<uint64_t> diag_sum(zero);
    while (i < phase1_end) {
        size_t block_end = std::min(phase1_end, i + 8);
        for (; i < block_end; ++i)
            diag_sum += column(i).D0 >> 63;

        native_simd<uint64_t> curr = max_v + native_simd<uint64_t>(static_cast<uint64_t>(i)) - diag_sum;
        failed |= curr > break_score;
        if (all_failed()) break;
    }
    native_simd<uint64_t> curr_dist = max_v + native_simd<uint64_t>(static_cast<uint64_t>(i)) - diag_sum;
    failed |= curr_dist > break_score;

    /* Phase 2: the lanes switch from the diagonal to the last row at different columns */
    if (!all_failed()) {
        for (; i < n; ++i) {
            auto c = column(i);

            const native_simd<uint64_t> col(static_cast<uint64_t>(i));
            horizontal_mask |= (switch_col == col) & horizontal_start;
            native_simd<uint64_t> on_diagonal = switch_col > col;

            curr_dist += ((~c.D0) >> 63) & on_diagonal;
            curr_dist -= ~((c.HP & horizontal_mask) == zero);
            curr_dist += ~((c.HN & horizontal_mask) == zero);
            horizontal_mask = horizontal_mask >> 1;

            failed |= curr_dist > break_score;
            if ((i & 7) == 7 && all_failed()) break;
        }
    }

    std::array<uint64_t, lanes> failed_res, dist_;
    failed.storeu(failed_res.data());
    curr_dist.storeu(dist_.data());
    for (size_t j = 0; j < lanes; ++j) {
        if (!active[j]) continue;
        dists[j] = (!failed_res[j] && dist_[j] <= max) ? static_cast<size_t>(dist_[j]) : max + 1;
    }
}

/**
 * @brief blockwise OSA distance of a group of native_simd<uint64_t>::size strings (one per lane) against
 * s2. See MultiLongPatternStorage for the layout of the bitvectors.
 *
 * Instead of tracking the score of the last bit of every string, the distance is calculated from the
 * vertical deltas in the final column: D[m][n] = D[0][n] + sum(VP) - sum(VN).
 *
 * The Ukkonen band only depends on the diagonals, which are the same for all lanes, so all lanes process
 * the same blocks in every column. Strings which differ by more than max in length are ignored.
 *
 * @param dists   result array with `lanes` elements. Receives the distance for every lane, or max + 1 when
 *                it exceeds max
 */
template <typename InputIt2>
void osa_simd_blockwise(size_t* dists, const BlockPatternMatchVector& PM, size_t word_offset, size_t words,
                        const size_t* lens1, const Range<InputIt2>& s2, size_t max)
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

    /* the band is the union of the diagonals [lo, hi] (column - row), that can be part of a path with at
     * most max edits, of all lanes */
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
        ptrdiff_t lo = std::min<ptrdiff_t>(0, delta) - half;
        ptrdiff_t hi = std::max<ptrdiff_t>(0, delta) + half;
        band_lo = any_active ? std::min(band_lo, lo) : lo;
        band_hi = any_active ? std::max(band_hi, hi) : hi;
        any_active = true;
    }

    if (!any_active) return;

    /* small band optimization: the band fits into a single word */
    if (max <= 31) {
        bool small_band = true;
        for (size_t j = 0; j < lanes; ++j)
            if (active[j] && lens1[j] <= max) small_band = false;

        if (small_band) {
            osa_simd_small_band(dists, PM, word_offset, words, lens1, active, s2, max);
            return;
        }
    }

    std::vector<uint64_t> VP(words * lanes, ~UINT64_C(0));
    std::vector<uint64_t> VN(words * lanes, 0);
    /* D0 and PM of the previous row of every block. They are required for transpositions */
    std::vector<uint64_t> D0s(words * lanes, 0);
    std::vector<uint64_t> PMs(words * lanes, 0);

    /* T is the score D[64 * first_block][column] of the row above the first block of the band */
    std::array<uint64_t, lanes> T;
    T.fill(0);
    size_t first_block = 0;

    const native_simd<uint64_t> one(static_cast<uint64_t>(1));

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
        native_simd<uint64_t> HN_carry(static_cast<uint64_t>(0));
        const uint64_t* PM_row = nullptr;
        RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) PM_row = PM.get_row(word_offset, *iter_s2);
        auto get_PM_block = [&](size_t block) {
            return extended_ascii_only ? PM_row + block * lanes
                                       : PM.get_row(word_offset + block * lanes, *iter_s2);
        };

        /* a transposition can cross a block boundary. The bit that is shifted into the first block of the
         * band comes from the block above it, which is not part of the band anymore. */
        native_simd<uint64_t> TR_carry(static_cast<uint64_t>(0));
        if (first_block > 0) {
            native_simd<uint64_t> PM_prev(get_PM_block(first_block - 1));
            native_simd<uint64_t> D0_prev(&D0s[(first_block - 1) * lanes]);
            TR_carry = andnot(PM_prev, D0_prev) >> 63;
        }

        for (size_t block = first_block; block <= last_block; ++block) {
            const uint64_t* PM_block = get_PM_block(block);

            native_simd<uint64_t> VP_b(&VP[block * lanes]);
            native_simd<uint64_t> VN_b(&VN[block * lanes]);

            /* Step 1: Computing D0 */
            native_simd<uint64_t> PM_b(PM_block);
            native_simd<uint64_t> X = PM_b | HN_carry;
            native_simd<uint64_t> D0 = (((X & VP_b) + VP_b) ^ VP_b) | X | VN_b;

            /* transposition */
            native_simd<uint64_t> D0_old(&D0s[block * lanes]);
            native_simd<uint64_t> PM_old(&PMs[block * lanes]);
            native_simd<uint64_t> TR_bits = andnot(PM_b, D0_old);
            D0 = D0 | (((TR_bits << 1) | TR_carry) & PM_old);
            TR_carry = TR_bits >> 63;
            D0.storeu(&D0s[block * lanes]);
            PM_b.storeu(&PMs[block * lanes]);

            /* Step 2: Computing HP and HN */
            native_simd<uint64_t> HP = VN_b | ~(D0 | VP_b);
            native_simd<uint64_t> HN = D0 & VP_b;

            native_simd<uint64_t> HP_carry_next = HP >> 63;
            native_simd<uint64_t> HN_carry_next = HN >> 63;

            /* Step 4: Computing VP and VN */
            HP = (HP << 1) | HP_carry;
            HN = (HN << 1) | HN_carry;
            HP_carry = HP_carry_next;
            HN_carry = HN_carry_next;

            (HN | ~(D0 | HP)).storeu(&VP[block * lanes]);
            (HP & D0).storeu(&VN[block * lanes]);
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

/**
 * @brief Bitparallel OSA distance for bands that fit into a single word (2 * max + 1 <= 64).
 *
 * The band slides along the diagonal, so bit k of every vector in row i refers to the position
 * i + k + max + 1 - 64 in s1. This requires s1 to be the shorter string with s1.size() > max.
 * To combine values of the previous row with the current row the vectors of the previous row
 * have to be shifted by one bit, since the band moved by one position.
 */
template <typename InputIt2>
size_t osa_hyrroe2003_small_band(const BlockPatternMatchVector& PM, size_t len1, const Range<InputIt2>& s2,
                                 size_t max)
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    assert(2 * max + 1 <= 64);
    assert(len1 > max);
    if (max < abs_diff(len1, s2.size())) return max + 1;

    /* only the first max + 1 cells of the first row are part of the band */
    uint64_t VP = ~UINT64_C(0) << (64 - max - 1);
    uint64_t VN = 0;
    /* D0 and PM of the previous row (in the frame of the previous row) */
    uint64_t D0_old = 0;
    uint64_t PM_old = 0;

    const size_t words = PM.size();
    size_t currDist = max;
    uint64_t diagonal_mask = UINT64_C(1) << 63;
    uint64_t horizontal_mask = UINT64_C(1) << 62;
    ptrdiff_t start_pos = static_cast<ptrdiff_t>(max) + 1 - 64;

    /* score can decrease along the horizontal, but not along the diagonal */
    const size_t break_score = 2 * max + s2.size() - len1;
    const size_t diagonal_rows = len1 - max;

    auto iter_s2 = s2.begin();
    for (size_t i = 0; i < s2.size(); ++i, ++iter_s2, ++start_pos) {
        const auto& ch = *iter_s2;
        /* Step 1: Computing D0 */
        uint64_t PM_j = 0;
        if (start_pos < 0) {
            PM_j = PM.get(0, ch) << (-start_pos);
        }
        else {
            size_t word = static_cast<size_t>(start_pos) / 64;
            size_t word_pos = static_cast<size_t>(start_pos) % 64;

            const uint64_t* PM_row = PM.get_row(word, ch);
            PM_j = PM_row[0] >> word_pos;

            if (word + 1 < words && word_pos != 0) {
                bool same_row = extended_ascii_only || (word + 1) % BlockPatternMatchVector::group_size != 0;
                PM_j |= (same_row ? PM_row[1] : PM.get(word + 1, ch)) << (64 - word_pos);
            }
        }

        /* transposition: the previous row is shifted by one bit relative to the current one */
        uint64_t TR = (~D0_old & (PM_j << 1)) & (PM_old >> 1);

        uint64_t X = PM_j;
        uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN | TR;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        if (i < diagonal_rows) {
            currDist += !bool(D0 & diagonal_mask);
        }
        else {
            currDist += bool(HP & horizontal_mask);
            currDist -= bool(HN & horizontal_mask);
            horizontal_mask >>= 1;
        }

        if (currDist > break_score) return max + 1;

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;
        D0_old = D0;
        PM_old = PM_j;
    }

    return (currDist <= max) ? currDist : max + 1;
}

/**
 * @brief Blockwise bitparallel OSA distance restricted to the Ukkonen band.
 *
 * Only the blocks which can contain a cell with a score <= max are calculated. This requires s1 to be
 * the shorter string.
 */
template <bool RecordMatrix, bool RecordBitRow, typename InputIt2>
auto osa_hyrroe2003_block(const BlockPatternMatchVector& PM, size_t len1, const Range<InputIt2>& s2,
                          size_t max = std::numeric_limits<size_t>::max(),
                          size_t stop_row = std::numeric_limits<size_t>::max())
    -> OSAResult<RecordMatrix, RecordBitRow>
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    OSAResult<RecordMatrix, RecordBitRow> res;
    if (max < abs_diff(len1, s2.size())) {
        res.dist = max + 1;
        return res;
    }

    /* upper bound */
    max = std::min(max, std::max(len1, s2.size()));

    struct Row {
        uint64_t VP;
        uint64_t VN;
        uint64_t D0;
        uint64_t PM;

        Row() : VP(~UINT64_C(0)), VN(0), D0(0), PM(0)
        {}
    };

    const size_t word_size = sizeof(uint64_t) * 8;
    const size_t words = PM.size();
    const uint64_t Last = UINT64_C(1) << ((len1 - 1) % word_size);

    std::vector<Row> vecs(words);
    std::vector<size_t> scores(words);
    for (size_t i = 0; i < words - 1; ++i)
        scores[i] = (i + 1) * word_size;
    scores[words - 1] = len1;

    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getOSAMatrixRef(res);
        size_t full_band = std::min(len1, 2 * max + 1);
        /* The band conditions below are loose (they keep up to 2 additional words on the right and the
         * block granularity adds up to 2 more), so the band is up to 4 words wider than the exact
         * band. */
        size_t full_band_words = std::min(words, full_band / word_size + 5);
        res_.VP = ShiftedBitMatrix<uint64_t>(s2.size(), full_band_words, ~UINT64_C(0));
        res_.VN = ShiftedBitMatrix<uint64_t>(s2.size(), full_band_words, 0);
    }

    /* first_block is the index of the first block in Ukkonen band. */
    size_t first_block = 0;
    /* last_block is the index of the last block in Ukkonen band. */
    size_t last_block =
        std::min(words, ceil_div(std::min(max, (max + len1 - s2.size()) / 2) + 1, word_size)) - 1;

    auto get_row_num = [&](size_t word) {
        if (word + 1 == words) return len1 - 1;
        return (word + 1) * word_size - 1;
    };

    /* stores the vectors of the current row, so the alignment can be split at this row */
    auto record_bit_row = [&](OSABitRow& out, size_t row) {
        if (first_block == 0)
            out.prev_score = row + 1;
        else {
            /* count backwards to find score at last position in previous block */
            size_t relevant_bits = std::min((first_block + 1) * 64, len1) % 64;
            uint64_t mask = ~UINT64_C(0);
            if (relevant_bits) mask >>= 64 - relevant_bits;

            out.prev_score = scores[first_block] + popcount(vecs[first_block].VN & mask) -
                             popcount(vecs[first_block].VP & mask);
        }

        out.first_block = first_block;
        out.last_block = last_block;
        out.vecs.clear();
        for (size_t word = first_block; word <= last_block; ++word)
            out.vecs.push_back({vecs[word].VP, vecs[word].VN});
    };

    RAPIDFUZZ_IF_CONSTEXPR (RecordBitRow) {
        /* the row before the first row is known without calculating anything: D[i, 0] = i */
        if (stop_row == 0) {
            auto& res_ = getOSABitRowRef(res);
            res_.prev_row.first_block = 0;
            res_.prev_row.last_block = words - 1;
            res_.prev_row.prev_score = 0;
            res_.prev_row.vecs.assign(words, OSAVecs{~UINT64_C(0), 0});
        }
    }

    /* Searching */
    auto iter_s2 = s2.begin();
    for (size_t row = 0; row < s2.size(); ++iter_s2, ++row) {
        uint64_t HP_carry = 1;
        uint64_t HN_carry = 0;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getOSAMatrixRef(res);
            res_.VP.set_offset(row, static_cast<ptrdiff_t>(first_block * word_size));
            res_.VN.set_offset(row, static_cast<ptrdiff_t>(first_block * word_size));
        }

        /* D0 of the previous row and PM of the current row for the previous word. They are required for
         * the transposition crossing a word boundary. */
        uint64_t D0_last = 0;
        uint64_t PM_last = 0;
        if (first_block > 0) {
            D0_last = vecs[first_block - 1].D0;
            PM_last = PM.get(first_block - 1, *iter_s2);
        }

        auto advance_block = [&](size_t word, uint64_t PM_j) {
            Row& cur = vecs[word];
            uint64_t VN = cur.VN;
            uint64_t VP = cur.VP;
            uint64_t D0 = cur.D0;
            uint64_t PM_j_old = cur.PM;

            /* Step 1: Computing D0 */
            uint64_t TR = ((((~D0) & PM_j) << 1) | (((~D0_last) & PM_last) >> 63)) & PM_j_old;
            uint64_t X = PM_j | HN_carry;
            uint64_t D0_new = (((X & VP) + VP) ^ VP) | X | VN | TR;

            /* Step 2: Computing HP and HN */
            uint64_t HP = VN | ~(D0_new | VP);
            uint64_t HN = D0_new & VP;

            uint64_t HP_carry_temp = HP_carry;
            uint64_t HN_carry_temp = HN_carry;
            if (word < words - 1) {
                HP_carry = HP >> 63;
                HN_carry = HN >> 63;
            }
            else {
                HP_carry = bool(HP & Last);
                HN_carry = bool(HN & Last);
            }

            /* Step 3: Computing Vp and VN */
            HP = (HP << 1) | HP_carry_temp;
            HN = (HN << 1) | HN_carry_temp;

            cur.VP = HN | ~(D0_new | HP);
            cur.VN = HP & D0_new;
            cur.D0 = D0_new;
            cur.PM = PM_j;

            RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
                auto& res_ = getOSAMatrixRef(res);
                res_.VP[row][word - first_block] = cur.VP;
                res_.VN[row][word - first_block] = cur.VN;
            }

            D0_last = D0;
            PM_last = PM_j;

            return static_cast<int64_t>(HP_carry) - static_cast<int64_t>(HN_carry);
        };

        /* 1 byte characters fetch the row once, others reload it at the start of each group */
        const uint64_t* PM_row = extended_ascii_only ? PM.get_row(0, *iter_s2) + first_block : nullptr;
        for (size_t word = first_block; word <= last_block; word++) {
            if (!extended_ascii_only &&
                (word == first_block || word % BlockPatternMatchVector::group_size == 0))
                PM_row = PM.get_row(word, *iter_s2);
            scores[word] =
                static_cast<size_t>(static_cast<ptrdiff_t>(scores[word]) + advance_block(word, *PM_row++));
        }

        max = static_cast<size_t>(
            std::min(static_cast<ptrdiff_t>(max),
                     static_cast<ptrdiff_t>(scores[last_block]) +
                         std::max(static_cast<ptrdiff_t>(s2.size()) - static_cast<ptrdiff_t>(row) - 1,
                                  static_cast<ptrdiff_t>(len1) -
                                      (static_cast<ptrdiff_t>((1 + last_block) * word_size - 1) - 1))));

        /*---------- Adjust number of blocks according to Ukkonen ----------*/

        /* Band adjustment: last_block
         * If block is not beneath band, calculate next block. Only next because others are certainly
         * beneath band. */
        if (last_block + 1 < words) {
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + len1) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            if (static_cast<ptrdiff_t>(get_row_num(last_block)) < cond) {
                last_block++;
                vecs[last_block] = Row();

                size_t chars_in_block = (last_block + 1 == words) ? ((len1 - 1) % word_size + 1) : 64;
                scores[last_block] = scores[last_block - 1] + chars_in_block -
                                     opt_static_cast<size_t>(HP_carry) + opt_static_cast<size_t>(HN_carry);
                scores[last_block] =
                    static_cast<size_t>(static_cast<ptrdiff_t>(scores[last_block]) +
                                        advance_block(last_block, PM.get(last_block, *iter_s2)));
            }
        }

        for (;;) {
            /* in band if score <= k where score >= score_last - word_size + 1 */
            bool in_band_cond1 = scores[last_block] < max + word_size;

            /* in band if row <= max - score - len2 + len1 + i
             * if the condition is met for the first cell in the block, it
             * is met for all other cells in the blocks as well
             */
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + len1 + 1) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(last_block)) <= cond;

            if (in_band_cond1 && in_band_cond2) break;

            /* distance is larger than max, so band stops to exist */
            if (last_block == first_block) {
                res.dist = max + 1;
                return res;
            }
            --last_block;
        }

        /* Band adjustment: first_block */
        for (; first_block < last_block; ++first_block) {
            bool in_band_cond1 = scores[first_block] < max + word_size;

            /* in band if row >= score - max - len2 + len1 + i
             * if this condition is met for the last cell in the block, it
             * is met for all other cells in the blocks as well
             */
            ptrdiff_t cond = static_cast<ptrdiff_t>(scores[first_block] + len1 + row) -
                             static_cast<ptrdiff_t>(max + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(first_block)) >= cond;

            if (in_band_cond1 && in_band_cond2) break;
        }

        RAPIDFUZZ_IF_CONSTEXPR (RecordBitRow) {
            auto& res_ = getOSABitRowRef(res);
            if (row + 1 == stop_row) record_bit_row(res_.prev_row, row);

            if (row == stop_row) {
                record_bit_row(res_.row, row);
                /* unknown so make sure it is <= max */
                res_.dist = 0;
                return res;
            }
        }
    }

    if (last_block + 1 != words) {
        res.dist = max + 1;
        return res;
    }

    res.dist = scores[words - 1];
    if (res.dist > max) res.dist = max + 1;
    return res;
}

/**
 * @brief recover alignment from bitparallel OSA matrix
 *
 * Only the vertical delta vectors are available. The cell D[i, j] is reached from
 * - D[i - 1, j] (deletion) if VP_j[i] is set
 * - D[i, j - 1] (insertion) if VN_{j-1}[i] is set
 * - D[i - 1, j - 1] (match) if s1[i] == s2[j]
 * - D[i - 2, j - 2] (transposition) if the characters are exchanged. When none of the above applies, the
 *   diagonal does not lead to the score of D[i, j] (it can only be reached by a replacement, which is
 *   more expensive than the transposition), so the transposition is the only remaining option.
 * - D[i - 1, j - 1] (replacement) otherwise
 */
template <typename InputIt1, typename InputIt2>
void osa_recover_alignment(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                           const OSAResult<true, false>& matrix, size_t src_pos, size_t dest_pos,
                           size_t editop_pos)
{
    size_t dist = matrix.dist;
    size_t col = s1.size();
    size_t row = s2.size();

    while (row && col) {
        /* Deletion */
        if (matrix.VP.test_bit(row - 1, col - 1)) {
            assert(dist > 0);
            dist--;
            col--;
            editops[editop_pos + dist] = {EditType::Delete, col + src_pos, row + dest_pos};
        }
        /* Insertion */
        else if (row > 1 && matrix.VN.test_bit(row - 2, col - 1)) {
            assert(dist > 0);
            dist--;
            row--;
            editops[editop_pos + dist] = {EditType::Insert, col + src_pos, row + dest_pos};
        }
        /* Match */
        else if (s1[col - 1] == s2[row - 1]) {
            col--;
            row--;
        }
        /* Transposition */
        else if (row > 1 && col > 1 && s1[col - 1] == s2[row - 2] && s1[col - 2] == s2[row - 1]) {
            assert(dist > 0);
            dist--;
            col -= 2;
            row -= 2;
            editops[editop_pos + dist] = {EditType::Transpose, col + src_pos, row + dest_pos,
                                          col + 1 + src_pos, row + 1 + dest_pos};
        }
        /* Replacement */
        else {
            assert(dist > 0);
            dist--;
            col--;
            row--;
            editops[editop_pos + dist] = {EditType::Replace, col + src_pos, row + dest_pos};
        }
    }

    while (col) {
        dist--;
        col--;
        editops[editop_pos + dist] = {EditType::Delete, col + src_pos, row + dest_pos};
    }

    while (row) {
        dist--;
        row--;
        editops[editop_pos + dist] = {EditType::Insert, col + src_pos, row + dest_pos};
    }
}

template <typename InputIt1, typename InputIt2>
void osa_align(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
               size_t max = std::numeric_limits<size_t>::max(), size_t src_pos = 0, size_t dest_pos = 0,
               size_t editop_pos = 0)
{
    /* upper bound */
    max = std::min(max, std::max(s1.size(), s2.size()));

    OSAResult<true, false> matrix;
    if (s1.empty() || s2.empty())
        matrix.dist = s1.size() + s2.size();
    else if (s1.size() <= 64)
        matrix = osa_hyrroe2003<true>(PatternMatchVector(s1), s1.size(), s2);
    else
        matrix = osa_hyrroe2003_block<true, false>(BlockPatternMatchVector(s1), s1.size(), s2, max);

    assert(matrix.dist <= max);
    if (matrix.dist != 0) {
        if (editops.size() == 0) editops.resize(matrix.dist);

        osa_recover_alignment(editops, s1, s2, matrix, src_pos, dest_pos, editop_pos);
    }
}

/**
 * @brief scores of the cells of a row of the OSA matrix that are part of the Ukkonen band
 */
struct OSAScores {
    size_t first_pos;
    std::vector<size_t> scores;

    /* returns false when the position is outside of the band */
    bool get(size_t pos, size_t& score) const
    {
        if (pos < first_pos || pos - first_pos >= scores.size()) return false;
        score = scores[pos - first_pos];
        return true;
    }
};

static inline OSAScores osa_row_scores(const OSABitRow& row, size_t len1)
{
    OSAScores res;
    res.first_pos = row.first_block * 64;
    size_t last_pos = std::min(len1, (row.last_block + 1) * 64);

    res.scores.resize(last_pos - res.first_pos + 1);
    assume(res.scores.size() != 0);
    assume(res.scores.data() != nullptr);
    res.scores[0] = row.prev_score;
    for (size_t i = res.first_pos; i < last_pos; ++i) {
        const OSAVecs& vecs = row.vecs[i / 64 - row.first_block];
        uint64_t col_mask = UINT64_C(1) << (i % 64);

        size_t score = res.scores[i - res.first_pos];
        score -= bool(vecs.VN & col_mask);
        score += bool(vecs.VP & col_mask);
        res.scores[i - res.first_pos + 1] = score;
    }

    return res;
}

/**
 * @brief position where the alignment is split by Hirschbergs algorithm
 *
 * The alignment is split into
 *   s1[0:left_s1] -> s2[0:left_s2]    (left_score edits)
 *   an optional transposition of s1[left_s1:right_s1] and s2[left_s2:right_s2] (1 edit)
 *   s1[right_s1:] -> s2[right_s2:]    (right_score edits)
 */
struct OSAHirschbergPos {
    size_t left_score;
    size_t right_score;
    size_t left_s1;
    size_t left_s2;
    size_t right_s1;
    size_t right_s2;
    bool transpose;
};

/**
 * @param max initial upper bound for the distance. When the distance is larger, the bound is doubled until
 * it is large enough, so max only affects the runtime and not the result.
 */
template <typename InputIt1, typename InputIt2>
OSAHirschbergPos osa_find_hirschberg_pos(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                         size_t max = std::numeric_limits<size_t>::max())
{
    assert(s1.size() > 1);
    assert(s2.size() > 1);

    const size_t len1 = s1.size();
    const size_t left_size = s2.size() / 2;
    const size_t right_size = s2.size() - left_size;

    /* the pattern match vectors do not depend on max, so they are reused when max needs to be increased */
    auto s1_rev = s1.reversed();
    auto s2_rev = s2.reversed();
    BlockPatternMatchVector PM_left(s1);
    BlockPatternMatchVector PM_right(s1_rev);

    /* upper bound of the distance, so there is no need for a larger band */
    const size_t upper_bound = std::max(len1, s2.size());

    while (true) {
        max = std::min(max, upper_bound);

        /* The alignment has to either contain a cell in the row left_size, or a transposition that jumps
         * from the row left_size - 1 to the row left_size + 1. Therefore both of these rows are required
         * for the left and the right side. */
        auto left_row = osa_hyrroe2003_block<false, true>(PM_left, len1, s2, max, left_size - 1);
        if (left_row.dist > max) {
            max = max ? max * 2 : 1;
            continue;
        }

        auto right_row = osa_hyrroe2003_block<false, true>(PM_right, len1, s2_rev, max, right_size - 1);
        if (right_row.dist > max) {
            max = max ? max * 2 : 1;
            continue;
        }

        OSAScores left = osa_row_scores(left_row.row, len1);
        OSAScores left_prev = osa_row_scores(left_row.prev_row, len1);
        OSAScores right = osa_row_scores(right_row.row, len1);
        OSAScores right_prev = osa_row_scores(right_row.prev_row, len1);

        OSAHirschbergPos hpos = {};
        size_t best_score = std::numeric_limits<size_t>::max();

        /* the alignment contains the cell (i, left_size) */
        for (size_t i = 0; i < left.scores.size(); ++i) {
            size_t pos = left.first_pos + i;
            size_t right_score;
            if (!right.get(len1 - pos, right_score)) continue;

            if (left.scores[i] + right_score < best_score) {
                best_score = left.scores[i] + right_score;
                hpos.left_score = left.scores[i];
                hpos.right_score = right_score;
                hpos.left_s1 = hpos.right_s1 = pos;
                hpos.left_s2 = hpos.right_s2 = left_size;
                hpos.transpose = false;
            }
        }

        /* the alignment transposes s1[pos - 2] and s1[pos - 1] with s2[left_size - 1] and s2[left_size] */
        for (size_t pos = 2; pos <= len1; ++pos) {
            if (s1[pos - 2] != s2[left_size] || s1[pos - 1] != s2[left_size - 1] ||
                s1[pos - 2] == s1[pos - 1])
                continue;

            size_t left_score, right_score;
            if (!left_prev.get(pos - 2, left_score) || !right_prev.get(len1 - pos, right_score)) continue;

            if (left_score + 1 + right_score < best_score) {
                best_score = left_score + 1 + right_score;
                hpos.left_score = left_score;
                hpos.right_score = right_score;
                hpos.left_s1 = pos - 2;
                hpos.right_s1 = pos;
                hpos.left_s2 = left_size - 1;
                hpos.right_s2 = left_size + 1;
                hpos.transpose = true;
            }
        }

        if (best_score > max) {
            max = max ? max * 2 : 1;
            continue;
        }

        return hpos;
    }
}

template <typename InputIt1, typename InputIt2>
void osa_align_hirschberg(Editops& editops, Range<InputIt1> s1, Range<InputIt2> s2, size_t src_pos = 0,
                          size_t dest_pos = 0, size_t editop_pos = 0,
                          size_t max = std::numeric_limits<size_t>::max(), bool max_is_guess = false)
{
    /* prefix and suffix are no-ops, which do not need to be added to the editops */
    StringAffix affix = remove_common_affix(s1, s2);
    src_pos += affix.prefix_len;
    dest_pos += affix.prefix_len;

    max = std::min(max, std::max(s1.size(), s2.size()));
    size_t full_band = std::min(s1.size(), 2 * max + 1);

    size_t matrix_size = 2 * full_band * s2.size() / 8;
    if (s1.size() < 65 || s2.size() < 10) {
        /* a band does not help for tiny inputs, so a guess is not required */
        osa_align(editops, s1, s2, std::max(s1.size(), s2.size()), src_pos, dest_pos, editop_pos);
    }
    else if (!max_is_guess && matrix_size < 1024 * 1024) {
        osa_align(editops, s1, s2, max, src_pos, dest_pos, editop_pos);
    }
    /* Hirschbergs algorithm */
    else {
        auto hpos = osa_find_hirschberg_pos(s1, s2, max);
        size_t total = hpos.left_score + hpos.right_score + (hpos.transpose ? 1 : 0);

        if (editops.size() == 0) editops.resize(total);

        osa_align_hirschberg(editops, s1.subseq(0, hpos.left_s1), s2.subseq(0, hpos.left_s2), src_pos,
                             dest_pos, editop_pos, hpos.left_score);

        size_t right_editop_pos = editop_pos + hpos.left_score;
        if (hpos.transpose) {
            editops[right_editop_pos] = {EditType::Transpose, src_pos + hpos.left_s1, dest_pos + hpos.left_s2,
                                         src_pos + hpos.left_s1 + 1, dest_pos + hpos.left_s2 + 1};
            right_editop_pos++;
        }

        osa_align_hirschberg(editops, s1.subseq(hpos.right_s1), s2.subseq(hpos.right_s2),
                             src_pos + hpos.right_s1, dest_pos + hpos.right_s2, right_editop_pos,
                             hpos.right_score);
    }
}

class OSA : public DistanceBase<OSA, size_t, 0, std::numeric_limits<int64_t>::max()> {
    friend DistanceBase<OSA, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend NormalizedMetricBase<OSA>;

    template <typename InputIt1, typename InputIt2>
    static size_t maximum(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
    {
        return std::max(s1.size(), s2.size());
    }

    template <typename InputIt1, typename InputIt2>
    static size_t _distance(Range<InputIt1> s1, Range<InputIt2> s2, size_t score_cutoff, size_t score_hint)
    {
        if (s2.size() < s1.size()) return _distance(s2, s1, score_cutoff, score_hint);

        remove_common_affix(s1, s2);
        if (s1.empty())
            return (s2.size() <= score_cutoff) ? s2.size() : score_cutoff + 1;
        else if (s1.size() < 64)
            return osa_hyrroe2003<false>(PatternMatchVector(s1), s1.size(), s2, score_cutoff).dist;

        /* upper bound */
        score_cutoff = std::min(score_cutoff, s2.size());
        if (score_cutoff < s2.size() - s1.size()) return score_cutoff + 1;

        if (2 * score_cutoff + 1 <= 64)
            return osa_hyrroe2003_small_band(BlockPatternMatchVector(s1), s1.size(), s2, score_cutoff);
        else
            return osa_hyrroe2003_block<false, false>(BlockPatternMatchVector(s1), s1.size(), s2,
                                                      score_cutoff)
                .dist;
    }
};

template <typename InputIt1, typename InputIt2>
Editops osa_editops(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_hint)
{
    Editops editops;
    if (score_hint < 31) score_hint = 31;

    size_t max = std::max(s1.size(), s2.size());
    /* A useful score_hint is only used as a guess for the band, which Hirschbergs algorithm grows when it
     * is too small. A hint close to the maximum is ignored, since it saves too little runtime. For short
     * strings recording the full matrix is faster than searching for the band, so the hint is ignored
     * below full_matrix_len. */
    static constexpr size_t full_matrix_len = 768;
    bool max_is_guess = false;
    if (max >= full_matrix_len && score_hint <= (max - 1) / 2) {
        max = score_hint;
        max_is_guess = true;
    }

    osa_align_hirschberg(editops, s1, s2, 0, 0, 0, max, max_is_guess);

    editops.set_src_len(s1.size());
    editops.set_dest_len(s2.size());
    return editops;
}

} // namespace detail
} // namespace rapidfuzz
