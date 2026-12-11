
/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include <cstdint>
#include <rapidfuzz/details/PatternMatchVector.hpp>
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/details/common.hpp>
#include <rapidfuzz/details/distance.hpp>
#include <rapidfuzz/details/simd.hpp>

namespace rapidfuzz {
namespace detail {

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
template <typename PM_Vec, typename InputIt1, typename InputIt2>
size_t osa_hyrroe2003(const PM_Vec& PM, const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    /* VP is set to 1^m. Shifting by bitwidth would be undefined behavior */
    uint64_t VP = ~UINT64_C(0);
    uint64_t VN = 0;
    uint64_t D0 = 0;
    uint64_t PM_j_old = 0;
    size_t currDist = s1.size();
    assert(s1.size() != 0);

    /* mask used when computing D[m,j] in the paper 10^(m-1) */
    uint64_t mask = UINT64_C(1) << (s1.size() - 1);

    /* Searching */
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
        currDist += bool(HP & mask);
        currDist -= bool(HN & mask);

        /* Step 4: Computing Vp and VN */
        HP = (HP << 1) | 1;
        HN = (HN << 1);

        VP = HN | ~(D0 | HP);
        VN = HP & D0;
        PM_j_old = PM_j;
    }

    return (currDist <= max) ? currDist : max + 1;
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
#endif

/**
 * @brief Bitparallel OSA distance for bands that fit into a single word (2 * max + 1 <= 64).
 *
 * The band slides along the diagonal, so bit k of every vector in row i refers to the position
 * i + k + max + 1 - 64 in s1. This requires s1 to be the shorter string with s1.size() > max.
 * To combine values of the previous row with the current row the vectors of the previous row
 * have to be shifted by one bit, since the band moved by one position.
 */
template <typename InputIt1, typename InputIt2>
size_t osa_hyrroe2003_small_band(const BlockPatternMatchVector& PM, const Range<InputIt1>& s1,
                                 const Range<InputIt2>& s2, size_t max)
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    assert(2 * max + 1 <= 64);
    assert(s1.size() > max);
    if (max < abs_diff(s1.size(), s2.size())) return max + 1;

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
    const size_t break_score = 2 * max + s2.size() - s1.size();
    const size_t diagonal_rows = s1.size() - max;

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
template <typename InputIt1, typename InputIt2>
size_t osa_hyrroe2003_block(const BlockPatternMatchVector& PM, const Range<InputIt1>& s1,
                            const Range<InputIt2>& s2, size_t max = std::numeric_limits<size_t>::max())
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_value_t<InputIt2>>();

    if (max < abs_diff(s1.size(), s2.size())) return max + 1;

    /* upper bound */
    max = std::min(max, std::max(s1.size(), s2.size()));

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
    const uint64_t Last = UINT64_C(1) << ((s1.size() - 1) % word_size);

    std::vector<Row> vecs(words);
    std::vector<size_t> scores(words);
    for (size_t i = 0; i < words - 1; ++i)
        scores[i] = (i + 1) * word_size;
    scores[words - 1] = s1.size();

    /* first_block is the index of the first block in Ukkonen band. */
    size_t first_block = 0;
    /* last_block is the index of the last block in Ukkonen band. */
    size_t last_block =
        std::min(words, ceil_div(std::min(max, (max + s1.size() - s2.size()) / 2) + 1, word_size)) - 1;

    auto get_row_num = [&](size_t word) {
        if (word + 1 == words) return s1.size() - 1;
        return (word + 1) * word_size - 1;
    };

    /* Searching */
    auto iter_s2 = s2.begin();
    for (size_t row = 0; row < s2.size(); ++iter_s2, ++row) {
        uint64_t HP_carry = 1;
        uint64_t HN_carry = 0;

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
                                  static_cast<ptrdiff_t>(s1.size()) -
                                      (static_cast<ptrdiff_t>((1 + last_block) * word_size - 1) - 1))));

        /*---------- Adjust number of blocks according to Ukkonen ----------*/

        /* Band adjustment: last_block
         * If block is not beneath band, calculate next block. Only next because others are certainly
         * beneath band. */
        if (last_block + 1 < words) {
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + s1.size()) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            if (static_cast<ptrdiff_t>(get_row_num(last_block)) < cond) {
                last_block++;
                vecs[last_block] = Row();

                size_t chars_in_block = (last_block + 1 == words) ? ((s1.size() - 1) % word_size + 1) : 64;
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
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + s1.size() + 1) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(last_block)) <= cond;

            if (in_band_cond1 && in_band_cond2) break;

            /* distance is larger than max, so band stops to exist */
            if (last_block == first_block) return max + 1;
            --last_block;
        }

        /* Band adjustment: first_block */
        for (; first_block < last_block; ++first_block) {
            bool in_band_cond1 = scores[first_block] < max + word_size;

            /* in band if row >= score - max - len2 + len1 + i
             * if this condition is met for the last cell in the block, it
             * is met for all other cells in the blocks as well
             */
            ptrdiff_t cond = static_cast<ptrdiff_t>(scores[first_block] + s1.size() + row) -
                             static_cast<ptrdiff_t>(max + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(first_block)) >= cond;

            if (in_band_cond1 && in_band_cond2) break;
        }
    }

    if (last_block + 1 != words) return max + 1;

    size_t dist = scores[words - 1];
    return (dist <= max) ? dist : max + 1;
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
            return osa_hyrroe2003(PatternMatchVector(s1), s1, s2, score_cutoff);

        /* upper bound */
        score_cutoff = std::min(score_cutoff, s2.size());
        if (score_cutoff < s2.size() - s1.size()) return score_cutoff + 1;

        if (2 * score_cutoff + 1 <= 64)
            return osa_hyrroe2003_small_band(BlockPatternMatchVector(s1), s1, s2, score_cutoff);
        else
            return osa_hyrroe2003_block(BlockPatternMatchVector(s1), s1, s2, score_cutoff);
    }
};

} // namespace detail
} // namespace rapidfuzz