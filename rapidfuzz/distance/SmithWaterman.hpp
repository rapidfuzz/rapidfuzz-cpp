/* SPDX-License-Identifier: MIT */

#pragma once
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/types.hpp"
#include "rapidfuzz/distance/SmithWaterman_impl.hpp"
#include <limits>
#include <vector>

namespace rapidfuzz {

/**
 * @addtogroup Distance
 * @{
 */

template <typename InputIt1, typename InputIt2>
size_t smith_waterman_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                               SmithWatermanWeightTable weights = {1, -1, -1},
                               size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::SmithWaterman::distance(first1, last1, first2, last2, weights, score_cutoff, score_cutoff);
}

template <typename Sentence1, typename Sentence2>
size_t smith_waterman_distance(const Sentence1& s1, const Sentence2& s2,
                               SmithWatermanWeightTable weights = {1, -1, -1},
                               size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::SmithWaterman::distance(s1, s2, weights, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the score of the best local alignment of two sequences according to
 * Smith and Waterman
 *
 * @details
 * A local alignment aligns a part of each sequence, so both of them can start and end with
 * characters that are not aligned. The algorithm is described by @cite smith_waterman_1981.
 * Gaps have a cost that is linear in their length. The time complexity is ``O(N * M)`` and
 * the memory usage is ``O(N)``.
 *
 * The distance and the normalized functions use the score of an alignment that matches all of
 * the shorter sequence as maximum, which is ``weights.match * min(len1, len2)``. So a sequence
 * that is part of the other one has a normalized similarity of 1.0. When exactly one of the
 * sequences is empty, the maximum and the distance are 0, while the normalized similarity is
 * 0.0 and the normalized distance 1.0.
 *
 * @tparam InputIt1 iterator of the first sequence
 * @tparam InputIt2 iterator of the second sequence
 *
 * @param first1 start of the first sequence
 * @param last1 end of the first sequence
 * @param first2 start of the second sequence
 * @param last2 end of the second sequence
 * @param weights
 *   The scores in the form (match, mismatch, gap). Default is {1, -1, -1}, so the
 *   similarity is the number of matches minus the number of mismatches and skipped
 *   characters. match has to be positive, while mismatch and gap can't be.
 *   Otherwise std::invalid_argument is thrown.
 * @param score_cutoff
 *   Optional argument for a score threshold. For a similarity < score_cutoff
 *   0 is returned instead. Default is 0, which deactivates this behaviour.
 *
 * @return score of the best local alignment of the two sequences
 */
template <typename InputIt1, typename InputIt2>
size_t smith_waterman_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                 SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    return detail::SmithWaterman::similarity(first1, last1, first2, last2, weights, score_cutoff,
                                             score_cutoff);
}

template <typename Sentence1, typename Sentence2>
size_t smith_waterman_similarity(const Sentence1& s1, const Sentence2& s2,
                                 SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    return detail::SmithWaterman::similarity(s1, s2, weights, score_cutoff, score_cutoff);
}

template <typename InputIt1, typename InputIt2>
double smith_waterman_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                          SmithWatermanWeightTable weights = {1, -1, -1},
                                          double score_cutoff = 1.0)
{
    return detail::SmithWaterman::normalized_distance(first1, last1, first2, last2, weights, score_cutoff,
                                                      score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double smith_waterman_normalized_distance(const Sentence1& s1, const Sentence2& s2,
                                          SmithWatermanWeightTable weights = {1, -1, -1},
                                          double score_cutoff = 1.0)
{
    return detail::SmithWaterman::normalized_distance(s1, s2, weights, score_cutoff, score_cutoff);
}

template <typename InputIt1, typename InputIt2>
double smith_waterman_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                            SmithWatermanWeightTable weights = {1, -1, -1},
                                            double score_cutoff = 0.0)
{
    return detail::SmithWaterman::normalized_similarity(first1, last1, first2, last2, weights, score_cutoff,
                                                        score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double smith_waterman_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                            SmithWatermanWeightTable weights = {1, -1, -1},
                                            double score_cutoff = 0.0)
{
    return detail::SmithWaterman::normalized_similarity(s1, s2, weights, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the best local alignment of two sequences as its score and the part of
 * each sequence that it covers
 *
 * @details
 * The score is the similarity. When no characters match, it is 0 and both parts are empty.
 *
 * When multiple alignments have the best score, the one that ends first in the second sequence
 * and then in the first sequence is returned. It starts where a traceback from this end to the
 * first cell with a score of 0 would stop, when that prefers aligning two characters over
 * skipping one of the first sequence over skipping one of the second sequence. This depends on
 * the order of the sequences, so swapping them does not always swap the two parts of the result.
 *
 * @tparam InputIt1 iterator of the first sequence
 * @tparam InputIt2 iterator of the second sequence
 *
 * @param first1 start of the first sequence
 * @param last1 end of the first sequence
 * @param first2 start of the second sequence
 * @param last2 end of the second sequence
 * @param weights
 *   The scores in the form (match, mismatch, gap). Default is {1, -1, -1}.
 *   match has to be positive, while mismatch and gap can't be.
 *   Otherwise std::invalid_argument is thrown.
 * @param score_cutoff
 *   Optional argument for a score threshold. For a score < score_cutoff
 *   an empty alignment with a score of 0 is returned instead. Default is 0,
 *   which deactivates this behaviour.
 *
 * @return the score, the part of the first sequence as src_start and src_end
 *   and the part of the second sequence as dest_start and dest_end
 */
template <typename InputIt1, typename InputIt2>
ScoreAlignment<size_t>
smith_waterman_alignment(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                         SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    return detail::smith_waterman_alignment(detail::make_range(first1, last1),
                                            detail::make_range(first2, last2), weights, score_cutoff);
}

template <typename Sentence1, typename Sentence2>
ScoreAlignment<size_t> smith_waterman_alignment(const Sentence1& s1, const Sentence2& s2,
                                                SmithWatermanWeightTable weights = {1, -1, -1},
                                                size_t score_cutoff = 0)
{
    return detail::smith_waterman_alignment(detail::make_range(s1), detail::make_range(s2), weights,
                                            score_cutoff);
}

template <typename CharT1>
struct CachedSmithWaterman : public detail::CachedSimilarityBase<CachedSmithWaterman<CharT1>, size_t, 0,
                                                                 std::numeric_limits<int64_t>::max()> {
    template <typename Sentence1>
    explicit CachedSmithWaterman(const Sentence1& s1_, SmithWatermanWeightTable aWeights = {1, -1, -1})
        : CachedSmithWaterman(detail::to_begin(s1_), detail::to_end(s1_), aWeights)
    {}

    template <typename InputIt1>
    CachedSmithWaterman(InputIt1 first1, InputIt1 last1, SmithWatermanWeightTable aWeights = {1, -1, -1})
        : s1(first1, last1), weights(aWeights)
    {
        detail::smith_waterman_check_weights(weights);
    }

private:
    friend detail::CachedSimilarityBase<CachedSmithWaterman<CharT1>, size_t, 0,
                                        std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedSmithWaterman<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return detail::smith_waterman_maximum(s1.size(), s2.size(), weights);
    }

    template <typename InputIt2>
    size_t _similarity(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t) const
    {
        return detail::smith_waterman_similarity(detail::make_range(s1), s2, weights, score_cutoff);
    }

    /* see detail::SmithWaterman::_normalized_distance */
    template <typename InputIt2>
    double _normalized_distance(const detail::Range<InputIt2>& s2, double score_cutoff,
                                double score_hint) const
    {
        if (maximum(s2) == 0 && s1.empty() != s2.empty()) return 1.0;

        return detail::CachedNormalizedMetricBase<CachedSmithWaterman<CharT1>>::_normalized_distance(
            s2, score_cutoff, score_hint);
    }

    std::vector<CharT1> s1;
    SmithWatermanWeightTable weights;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedSmithWaterman(const Sentence1& s1_, SmithWatermanWeightTable aWeights = {1, -1, -1})
    -> CachedSmithWaterman<char_type<Sentence1>>;

template <typename InputIt1>
CachedSmithWaterman(InputIt1 first1, InputIt1 last1, SmithWatermanWeightTable aWeights = {1, -1, -1})
    -> CachedSmithWaterman<iter_value_t<InputIt1>>;
#endif

/**@}*/

} // namespace rapidfuzz
