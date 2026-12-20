/* SPDX-License-Identifier: MIT */

#pragma once
#include "common.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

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

    std::vector<int64_t> cache(len1);
    int64_t best = 0;

    for (size_t pos2 = 0; pos2 < len2; ++pos2) {
        auto cache_iter = cache.begin();
        int64_t diag = 0;
        int64_t left = 0;

        for (size_t pos1 = 0; pos1 < len1; ++pos1) {
            int64_t up = *cache_iter;
            auto ch1 = *std::next(first1, static_cast<std::ptrdiff_t>(pos1));
            auto ch2 = *std::next(first2, static_cast<std::ptrdiff_t>(pos2));
            int64_t score = diag + ((ch1 == ch2) ? weights.match : weights.mismatch);
            score = std::max(score, up + weights.gap);
            score = std::max<int64_t>(score, 0);
            score = std::max(score, left + weights.gap);

            best = std::max(best, score);
            *cache_iter = score;
            ++cache_iter;
            diag = up;
            left = score;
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
