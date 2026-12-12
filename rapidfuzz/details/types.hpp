/* SPDX-License-Identifier: MIT */
/* Copyright © 2020 Max Bachmann */

#pragma once

#include "rapidfuzz/details/config.hpp"
#include <algorithm>
#include <stddef.h>
#include <stdexcept>
#include <stdint.h>
#include <vector>

namespace rapidfuzz {

/** @defgroup Types Types */

struct StringAffix {
    size_t prefix_len;
    size_t suffix_len;
};

/**
 * @brief Costs of the edit operations used by the Levenshtein distance
 * @ingroup Types
 */
struct LevenshteinWeightTable {
    size_t insert_cost;  /**< cost of inserting a character */
    size_t delete_cost;  /**< cost of deleting a character */
    size_t replace_cost; /**< cost of replacing a character by another one */
};

/**
 * @brief Scores used by the Smith-Waterman algorithm
 *
 * match has to be positive, while mismatch and gap can't be. They are 32 bit, so the score of two sequences,
 * which is calculated as int64_t, can't overflow as long as the shorter one has less than 2^32 elements.
 * It is returned as size_t, so match * min(len1, len2) has to fit into size_t as well.
 * @ingroup Types
 */
struct SmithWatermanWeightTable {
    int32_t match;    /**< score of two matching characters, has to be positive */
    int32_t mismatch; /**< score of two different characters, can't be positive */
    int32_t gap;      /**< score of a gap in one of the sequences, can't be positive */
};

/**
 * @brief Score of an alignment together with the parts of both sequences that it covers
 * @ingroup Types
 */
template <typename T>
struct ScoreAlignment {
    T score;           /**< resulting score of the algorithm */
    size_t src_start;  /**< index into the source string */
    size_t src_end;    /**< index into the source string */
    size_t dest_start; /**< index into the destination string */
    size_t dest_end;   /**< index into the destination string */

    ScoreAlignment() : score(T()), src_start(0), src_end(0), dest_start(0), dest_end(0)
    {}

    ScoreAlignment(T score_, size_t src_start_, size_t src_end_, size_t dest_start_, size_t dest_end_)
        : score(score_),
          src_start(src_start_),
          src_end(src_end_),
          dest_start(dest_start_),
          dest_end(dest_end_)
    {}
};

template <typename T>
inline bool operator==(const ScoreAlignment<T>& a, const ScoreAlignment<T>& b)
{
    return (a.score == b.score) && (a.src_start == b.src_start) && (a.src_end == b.src_end) &&
           (a.dest_start == b.dest_start) && (a.dest_end == b.dest_end);
}

} // namespace rapidfuzz
