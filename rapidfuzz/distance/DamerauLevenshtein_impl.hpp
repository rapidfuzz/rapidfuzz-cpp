/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/GrowingHashmap.hpp"
#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/distance/OSA_impl.hpp"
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

    if (s1.empty() || s2.empty()) {
        size_t dist = std::max(s1.size(), s2.size());
        return (dist <= max) ? dist : max + 1;
    }

    if (max == 0) return 1;

    /* DL <= OSA always, DL == OSA when OSA <= 2, and DL <= 1 iff OSA <= 1 */
    size_t osa_dist = OSA::distance(s1.begin(), s1.end(), s2.begin(), s2.end(), max, max);
    if (osa_dist <= 2 && osa_dist <= max) return osa_dist;
    if (max == 1) return max + 1;
    max = std::min(max, osa_dist);

    size_t maxVal = std::max(s1.size(), s2.size()) + 1;
    if (std::numeric_limits<int16_t>::max() > maxVal)
        return damerau_levenshtein_distance_zhao<int16_t>(s1, s2, max);
    else if (std::numeric_limits<int32_t>::max() > maxVal)
        return damerau_levenshtein_distance_zhao<int32_t>(s1, s2, max);
    else
        return damerau_levenshtein_distance_zhao<int64_t>(s1, s2, max);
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
    const size_t size = s1.size() + 2;

    std::vector<int64_t> buffer(3 * size, maxVal);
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
            int64_t temp = std::min({R1[j - 1] + (*iter_s1 != *iter_s2), R[j - 1] + 1, R1[j] + 1});

            if (*iter_s1 == *iter_s2) {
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
        while (p < len2 && s2[p] != s1[0])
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
        while (p < len1 && s1[p] != s2[0])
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
    const int64_t m = static_cast<int64_t>(len1);
    const int64_t n = static_cast<int64_t>(len2);
    const int64_t imid = static_cast<int64_t>(mid);

    DLTracePass fwd;
    DLTracePass bwd;
    damerau_levenshtein_trace_pass(fwd, s1, s2.subseq(0, mid));
    damerau_levenshtein_trace_pass(bwd, s1.reversed(), s2.subseq(mid).reversed());

    /* no crossing transposition: cut s1 at i */
    int64_t best_cost = std::numeric_limits<int64_t>::max();
    int64_t best_i = 0;
    for (int64_t i = 0; i <= m; ++i) {
        int64_t cost = fwd.H[static_cast<size_t>(i)] + bwd.H[static_cast<size_t>(m - i)];
        if (cost < best_cost) {
            best_cost = cost;
            best_i = i;
        }
    }

    /* crossing transposition of s1[u1], s1[u2] with s2[v1], s2[v2] (v2 < mid <= v1) */
    int64_t cc_cost = best_cost;
    int64_t cu1 = 0, cu2 = 0, cv1 = 0, cv2 = 0;
    bool crossing = false;

    /* adjacent in s2: v2 = mid - 1, v1 = mid */
    if (s2[mid - 1] != s2[mid]) {
        int64_t best_prefix = std::numeric_limits<int64_t>::max();
        int64_t best_u1 = 0;
        for (int64_t u2 = 1; u2 < m; ++u2) {
            int64_t u1 = u2 - 1;
            if (s1[static_cast<size_t>(u1)] == s2[mid]) {
                int64_t cand = fwd.Hprev[static_cast<size_t>(u1)] - u1;
                if (cand < best_prefix) {
                    best_prefix = cand;
                    best_u1 = u1;
                }
            }
            if (s1[static_cast<size_t>(u2)] == s2[mid - 1] &&
                best_prefix != std::numeric_limits<int64_t>::max())
            {
                int64_t cost = best_prefix + u2 + bwd.Hprev[static_cast<size_t>(m - (u2 + 1))];
                if (cost < cc_cost) {
                    cc_cost = cost;
                    crossing = true;
                    cu1 = best_u1;
                    cu2 = u2;
                    cv2 = imid - 1;
                    cv1 = imid;
                }
            }
        }
    }

    /* adjacent in s1 */
    for (int64_t u1 = 0; u1 + 1 < m; ++u1) {
        int64_t u2 = u1 + 1;
        if (s1[static_cast<size_t>(u1)] == s1[static_cast<size_t>(u2)]) continue;
        int64_t v2 = fwd.V[static_cast<size_t>(u2 + 1)];
        int64_t vr = bwd.V[static_cast<size_t>(m - u1)];
        if (v2 < 0 || vr < 0) continue;
        int64_t v1 = n - 1 - vr;
        int64_t cost = fwd.FR[static_cast<size_t>(u2 + 1)] + bwd.FR[static_cast<size_t>(m - u1)] + (v1 - v2);
        if (cost < cc_cost) {
            cc_cost = cost;
            crossing = true;
            cu1 = u1;
            cu2 = u2;
            cv1 = v1;
            cv2 = v2;
        }
    }

    if (!crossing) {
        size_t i = static_cast<size_t>(best_i);
        damerau_levenshtein_trace(ops, s1.subseq(0, i), s2.subseq(0, mid), src_pos, dest_pos);
        damerau_levenshtein_trace(ops, s1.subseq(i), s2.subseq(mid), src_pos + i, dest_pos + mid);
        return;
    }

    size_t u1 = static_cast<size_t>(cu1), u2 = static_cast<size_t>(cu2);
    size_t v1 = static_cast<size_t>(cv1), v2 = static_cast<size_t>(cv2);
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