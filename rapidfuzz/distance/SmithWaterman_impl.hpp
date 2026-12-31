/* SPDX-License-Identifier: MIT */

#pragma once
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/types.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace rapidfuzz {
namespace detail {

static inline void smith_waterman_check_weights(SmithWatermanWeightTable weights)
{
    if (weights.match <= 0 || weights.mismatch > 0 || weights.gap > 0)
        throw std::invalid_argument("match has to be positive, while mismatch and gap can't be");
}

/**
 * @brief score of an alignment that matches all of the shorter sequence
 *
 * When only one of the sequences is empty this is 0 as when both are, so the normalized distance handles that
 * case on its own.
 *
 * Every function calculates this before anything else, so this is where the weights are checked.
 */
static inline size_t smith_waterman_maximum(size_t len1, size_t len2, SmithWatermanWeightTable weights)
{
    smith_waterman_check_weights(weights);
    return checked_mul(std::min(len1, len2), static_cast<size_t>(weights.match));
}

static inline bool smith_waterman_can_reach_target(size_t rows_left, size_t len1, size_t match,
                                                   size_t row_best, size_t best, size_t score_cutoff)
{
    size_t target = std::max(score_cutoff, best + 1);
    /* Cap the product at the same bound as the maximum possible score. */
    return std::min(rows_left, len1) * match >= target - row_best;
}

/**
 * @brief score of the best local alignment with linear gap costs
 *
 * The algorithm is described by @cite smith_waterman_1981. Only the last row of the matrix is stored,
 * so this requires O(N) memory and O(N*M) time.
 */
template <typename InputIt1, typename InputIt2>
size_t smith_waterman_similarity(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                 SmithWatermanWeightTable weights, size_t score_cutoff)
{
    size_t maximum = smith_waterman_maximum(s1.size(), s2.size(), weights);
    if (maximum == 0 || score_cutoff > maximum) return 0;

    /* best score of an alignment that ends at the current character of s2 and each character of s1 */
    std::vector<int64_t> cache(s1.size());
    int64_t best = 0;
    size_t rows_left = s2.size();

    for (const auto& ch2 : s2) {
        auto cache_iter = cache.begin();
        int64_t diag = 0;
        int64_t left = 0;
        int64_t row_best = 0;

        for (const auto& ch1 : s1) {
            int64_t up = *cache_iter;
            int64_t score = diag + ((char_equal(ch1, ch2)) ? weights.match : weights.mismatch);
            score = std::max(score, up + weights.gap);
            score = std::max<int64_t>(score, 0);
            /* only this depends on the previous cell. Having it last keeps the dependency chain short */
            score = std::max(score, left + weights.gap);

            row_best = std::max(row_best, score);
            *cache_iter = score;
            ++cache_iter;
            diag = up;
            left = score;
        }

        best = std::max(best, row_best);
        --rows_left;
        if (static_cast<size_t>(best) == maximum) return maximum;
        if (!smith_waterman_can_reach_target(rows_left, s1.size(), static_cast<size_t>(weights.match),
                                             static_cast<size_t>(row_best), static_cast<size_t>(best),
                                             score_cutoff))
        {
            break;
        }
    }

    size_t sim = static_cast<size_t>(best);
    return (sim >= score_cutoff) ? sim : 0;
}

/**
 * @brief best local alignment including its position in both sequences
 *
 * This stores for each position where the alignment that ends there started, so it still only requires
 * O(N) memory. When multiple alignments have the best score, the one that ends first in s2 and then in s1
 * is returned. It starts where a traceback from this end to the first cell with a score of 0 would stop,
 * when that prefers aligning two characters over skipping one of s1 over skipping one of s2.
 */
template <typename InputIt1, typename InputIt2>
ScoreAlignment<size_t> smith_waterman_alignment(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                                SmithWatermanWeightTable weights, size_t score_cutoff)
{
    struct Cell {
        int64_t score;
        size_t s1_start;
        size_t s2_start;
    };

    ScoreAlignment<size_t> res;
    size_t maximum = smith_waterman_maximum(s1.size(), s2.size(), weights);
    if (maximum == 0 || score_cutoff > maximum) return res;

    std::vector<Cell> cache(s1.size() + 1, Cell{0, 0, 0});

    size_t s2_pos = 0;
    for (const auto& ch2 : s2) {
        auto cache_iter = cache.begin();
        Cell diag = *cache_iter;
        int64_t row_best = 0;

        size_t s1_pos = 0;
        for (const auto& ch1 : s1) {
            /* an alignment with a score of 0 is empty, so a new one starts here */
            Cell cell = (diag.score > 0) ? diag : Cell{0, s1_pos, s2_pos};
            cell.score += (char_equal(ch1, ch2)) ? weights.match : weights.mismatch;

            /* skip the character of s1 */
            if (cache_iter->score + weights.gap > cell.score) {
                cell = *cache_iter;
                cell.score += weights.gap;
            }
            /* skip the character of s2 */
            if ((cache_iter + 1)->score + weights.gap > cell.score) {
                cell = *(cache_iter + 1);
                cell.score += weights.gap;
            }
            if (cell.score < 0) cell.score = 0;

            ++cache_iter;
            ++s1_pos;
            diag = *cache_iter;
            *cache_iter = cell;
            row_best = std::max(row_best, cell.score);

            if (static_cast<size_t>(cell.score) > res.score) {
                res = ScoreAlignment<size_t>(static_cast<size_t>(cell.score), cell.s1_start, s1_pos,
                                             cell.s2_start, s2_pos + 1);
                if (res.score == maximum) return res;
            }
        }
        ++s2_pos;
        if (!smith_waterman_can_reach_target(s2.size() - s2_pos, s1.size(),
                                             static_cast<size_t>(weights.match),
                                             static_cast<size_t>(row_best), res.score, score_cutoff))
        {
            break;
        }
    }

    return (res.score >= score_cutoff) ? res : ScoreAlignment<size_t>();
}

class SmithWaterman : public SimilarityBase<SmithWaterman, size_t, 0, std::numeric_limits<int64_t>::max(),
                                            SmithWatermanWeightTable> {
    friend SimilarityBase<SmithWaterman, size_t, 0, std::numeric_limits<int64_t>::max(),
                          SmithWatermanWeightTable>;
    friend NormalizedMetricBase<SmithWaterman, SmithWatermanWeightTable>;

    template <typename InputIt1, typename InputIt2>
    static size_t maximum(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                          SmithWatermanWeightTable weights)
    {
        return smith_waterman_maximum(s1.size(), s2.size(), weights);
    }

    template <typename InputIt1, typename InputIt2>
    static size_t _similarity(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                              SmithWatermanWeightTable weights, size_t score_cutoff, size_t)
    {
        return smith_waterman_similarity(s1, s2, weights, score_cutoff);
    }

    /* NormalizedMetricBase returns 0.0 for a maximum of 0, which is only right when both sequences are empty.
     * When just one of them is, they are completely different */
    template <typename InputIt1, typename InputIt2>
    static double _normalized_distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                       SmithWatermanWeightTable weights, double score_cutoff,
                                       double score_hint)
    {
        if (smith_waterman_maximum(s1.size(), s2.size(), weights) == 0 && s1.empty() != s2.empty())
            return 1.0;

        return NormalizedMetricBase<SmithWaterman, SmithWatermanWeightTable>::_normalized_distance(
            s1, s2, weights, score_cutoff, score_hint);
    }

    template <typename InputIt1, typename InputIt2>
    static double _normalized_similarity(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                         SmithWatermanWeightTable weights, double score_cutoff,
                                         double score_hint)
    {
        if (smith_waterman_maximum(s1.size(), s2.size(), weights) == 0 && s1.empty() != s2.empty())
            return 0.0;

        return NormalizedMetricBase<SmithWaterman, SmithWatermanWeightTable>::_normalized_similarity(
            s1, s2, weights, score_cutoff, score_hint);
    }
};

} // namespace detail
} // namespace rapidfuzz
