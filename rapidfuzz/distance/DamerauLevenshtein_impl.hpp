/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#include <cassert>
#include <cstddef>
#include <limits>
#include <numeric>
#include <rapidfuzz/details/GrowingHashmap.hpp>
#include <rapidfuzz/details/Matrix.hpp>
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/details/common.hpp>
#include <rapidfuzz/details/distance.hpp>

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
 * based on the paper
 * "Linear space string correction algorithm using the Damerau-Levenshtein distance"
 * from Chunchun Zhao and Sartaj Sahni
 *
 * The calculation is restricted to an Ukkonen band. The distance never exceeds
 * max(len1, len2), so max is clamped to this value, which already skips the two corners of the matrix
 * without a score_cutoff. Any alignment passing through a cell on diagonal d (d = j - i) costs at least
 * |d| + |d - (len2 - len1)|, so cells outside of
 *   [min(0, delta) - slack, max(0, delta) + slack], slack = (max - |delta|) / 2
 * can not be part of an alignment with a cost <= max.
 *
 * The band is widened by one diagonal, since the transposition candidates use the match cell
 * (k, j) / (i, l), which is one diagonal further out than the cell the transposition starts from.
 * All cells that are read, but not calculated, are set to maxVal (infinity).
 */
template <typename IntType, typename InputIt1, typename InputIt2>
size_t damerau_levenshtein_distance_zhao(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    // todo check types
    IntType len1 = static_cast<IntType>(s1.size());
    IntType len2 = static_cast<IntType>(s2.size());
    IntType maxVal = static_cast<IntType>(std::max(len1, len2) + 1);
    assert(std::numeric_limits<IntType>::max() > maxVal);

    if (len1 == 0 || len2 == 0) {
        size_t dist = std::max(s1.size(), s2.size());
        return (dist <= max) ? dist : max + 1;
    }

    const int64_t delta = static_cast<int64_t>(len2) - static_cast<int64_t>(len1);
    const int64_t abs_delta = delta < 0 ? -delta : delta;
    const int64_t band_max = static_cast<int64_t>(std::min<size_t>(max, static_cast<size_t>(maxVal - 1)));
    if (band_max < abs_delta) return max + 1;

    const int64_t slack = (band_max - abs_delta) / 2;
    const int64_t diag_lo = std::min<int64_t>(0, delta) - slack - 1;
    const int64_t diag_hi = std::max<int64_t>(0, delta) + slack + 1;

    HybridGrowingHashmap<typename Range<InputIt1>::value_type, RowId<IntType>> last_row_id;
    /* single allocation for the three rows, FR and FR_row. Index -1 of every array is never written and
     * stays maxVal. */
    size_t size = s2.size() + 2;
    assume(size != 0);
    std::vector<IntType> buffer(5 * size, maxVal);
    IntType* const base = buffer.data() + 1;

    /* R2 = row i-2, R1 = row i-1, R = row i. Row 0 is the initial row and row -1 is infinity */
    IntType* R2 = base;
    IntType* R1 = base + size;
    IntType* R = base + 2 * size;
    std::iota(R, R + size - 1, IntType(0));
    IntType* FR = base + 3 * size;
    /* row in which FR was written, so FR from a row outside of the band is never used */
    IntType* FR_row = base + 4 * size;
    std::fill(FR_row - 1, FR_row - 1 + size, static_cast<IntType>(-2));

    auto iter_s1 = s1.begin();
    auto iter_s2_first = s2.begin();
    int64_t first_col = 1; /* column of iter_s2_first */
    for (int64_t i = 1; i <= len1; i++) {
        IntType* tmp = R2;
        R2 = R1;
        R1 = R;
        R = tmp;

        const int64_t jl = std::max<int64_t>(1, i + diag_lo);
        const int64_t jh = std::min<int64_t>(len2, i + diag_hi);
        for (; first_col < jl; ++first_col)
            ++iter_s2_first;

        /* everything that later rows read from this row is infinity unless it is calculated */
        for (int64_t j = jl - 1; j <= std::min<int64_t>(len2, jh + 1); ++j)
            R[j] = maxVal;
        if (jl == 1) R[0] = static_cast<IntType>(i);

        IntType last_col_id = -1;
        IntType T = maxVal;

        auto iter_s2 = iter_s2_first;
        for (IntType j = static_cast<IntType>(jl); j <= jh; j++) {
            int64_t diag = R1[j - 1] + static_cast<IntType>(*iter_s1 != *iter_s2);
            int64_t left = R[j - 1] + 1;
            int64_t up = R1[j] + 1;
            int64_t temp = std::min({diag, left, up});

            if (*iter_s1 == *iter_s2) {
                last_col_id = j;                     // last occurence of s1_i
                FR[j] = R1[j - 2];                   // save H_k-1,j-2
                FR_row[j] = static_cast<IntType>(i); // row of the saved value
                T = R2[j - 1];                       // save H_i-2,l-1
            }
            else {
                int64_t k = last_row_id.get(static_cast<uint64_t>(*iter_s2)).val;
                int64_t l = last_col_id;

                if ((j - l) == 1) {
                    if (FR_row[j] == k) {
                        int64_t transpose = FR[j] + (i - k);
                        temp = std::min(temp, transpose);
                    }
                }
                else if ((i - k) == 1) {
                    int64_t transpose = T + (j - l);
                    temp = std::min(temp, transpose);
                }
            }

            R[j] = static_cast<IntType>(std::min<int64_t>(temp, maxVal));
            iter_s2++;
        }
        last_row_id[*iter_s1].val = static_cast<IntType>(i);
        iter_s1++;
    }

    size_t dist = static_cast<size_t>(R[s2.size()]);
    return (dist <= max) ? dist : max + 1;
}

template <typename InputIt1, typename InputIt2>
size_t damerau_levenshtein_distance(Range<InputIt1> s1, Range<InputIt2> s2, size_t max)
{
    size_t min_edits = abs_diff(s1.size(), s2.size());
    if (min_edits > max) return max + 1;

    /* common affix does not effect Levenshtein distance */
    remove_common_affix(s1, s2);

    size_t maxVal = std::max(s1.size(), s2.size()) + 1;
    if (std::numeric_limits<int16_t>::max() > maxVal)
        return damerau_levenshtein_distance_zhao<int16_t>(s1, s2, max);
    else if (std::numeric_limits<int32_t>::max() > maxVal)
        return damerau_levenshtein_distance_zhao<int32_t>(s1, s2, max);
    else
        return damerau_levenshtein_distance_zhao<int64_t>(s1, s2, max);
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