/* SPDX-License-Identifier: MIT */

#pragma once
#include "common.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace rapidfuzz_reference {

struct SmithWatermanWeightTable {
    int32_t match;
    int32_t mismatch;
    int32_t gap;
};

/* each cell holds the score of the best alignment that ends there. An empty alignment has a score of 0 */
template <typename InputIt1, typename InputIt2>
size_t smith_waterman_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                 SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    size_t len1 = static_cast<size_t>(std::distance(first1, last1));
    size_t len2 = static_cast<size_t>(std::distance(first2, last2));

    Matrix<int64_t> matrix(len1 + 1, len2 + 1);
    int64_t best = 0;

    for (size_t pos1 = 0; pos1 < len1; ++pos1) {
        for (size_t pos2 = 0; pos2 < len2; ++pos2) {
            bool equal = first1[static_cast<ptrdiff_t>(pos1)] == first2[static_cast<ptrdiff_t>(pos2)];
            int64_t score = equal ? weights.match : weights.mismatch;

            matrix(pos1 + 1, pos2 + 1) =
                std::max({int64_t(0), matrix(pos1, pos2) + score, matrix(pos1, pos2 + 1) + weights.gap,
                          matrix(pos1 + 1, pos2) + weights.gap});
            best = std::max(best, matrix(pos1 + 1, pos2 + 1));
        }
    }

    size_t sim = static_cast<size_t>(best);
    return (sim >= score_cutoff) ? sim : 0;
}

template <typename Sentence1, typename Sentence2>
size_t smith_waterman_similarity(const Sentence1& s1, const Sentence2& s2,
                                 SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    return smith_waterman_similarity(std::begin(s1), std::end(s1), std::begin(s2), std::end(s2), weights,
                                     score_cutoff);
}

} // namespace rapidfuzz_reference
