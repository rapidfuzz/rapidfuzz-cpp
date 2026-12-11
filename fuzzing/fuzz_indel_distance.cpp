/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#include "../rapidfuzz_reference/Indel.hpp"
#include "fuzzing.hpp"
#include <limits>
#include <rapidfuzz/distance/Indel.hpp>
#include <stdexcept>
#include <string>

void validate_distance(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2, size_t score_cutoff)
{
    auto dist = rapidfuzz::indel_distance(s1, s2, score_cutoff);
    auto reference_dist = rapidfuzz_reference::indel_distance(s1, s2, score_cutoff);
    if (dist != reference_dist) {
        print_seq("s1: ", s1);
        print_seq("s2: ", s2);
        throw std::logic_error(std::string("indel distance failed (score_cutoff = ") +
                               std::to_string(score_cutoff) + std::string(", reference_score = ") +
                               std::to_string(reference_dist) + std::string(", score = ") +
                               std::to_string(dist) + ")");
    }
}

/*
 * Pointers to the same character type use the algorithm of Myers for long strings with few differences.
 * The iterator based API always uses the bit-parallel algorithms, which are validated against the
 * reference implementation for shorter strings above.
 */
template <typename CharT>
static void validate_long_pair(const std::vector<uint8_t>& narrow1, const std::vector<uint8_t>& narrow2)
{
    std::vector<CharT> s1 = widen<CharT>(narrow1);
    std::vector<CharT> s2 = widen<CharT>(narrow2);
    /* iterators of a deque are never converted to pointers, so they use the bit-parallel algorithms */
    std::deque<CharT> ref1(s1.begin(), s1.end());
    std::deque<CharT> ref2(s2.begin(), s2.end());
    size_t reference_dist = rapidfuzz::indel_distance(ref1.begin(), ref1.end(), ref2.begin(), ref2.end());

    for (size_t cutoff : interesting_cutoffs(reference_dist, s1.size(), s2.size())) {
        size_t expected = reference_dist <= cutoff ? reference_dist : cutoff + 1;
        size_t dist = rapidfuzz::indel_distance(s1.data(), s1.data() + s1.size(), s2.data(),
                                                s2.data() + s2.size(), cutoff);
        if (dist != expected) {
            print_seq("s1: ", s1);
            print_seq("s2: ", s2);
            throw std::logic_error(std::string("indel distance of pointers failed (score_cutoff = ") +
                                   std::to_string(cutoff) + std::string(", reference_score = ") +
                                   std::to_string(expected) + std::string(", score = ") +
                                   std::to_string(dist) + ")");
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::vector<uint8_t> s1, s2;
    if (!extract_strings(data, size, s1, s2)) return 0;

    validate_distance(s1, s2, 0);
    validate_distance(s1, s2, 1);
    validate_distance(s1, s2, 2);
    validate_distance(s1, s2, 3);
    validate_distance(s1, s2, 4);
    /* score_cutoff to trigger banded implementation */
    validate_distance(s1, s2, s1.size() / 2);
    validate_distance(s1, s2, s2.size() / 2);

    /* unrestricted */
    validate_distance(s1, s2, std::numeric_limits<size_t>::max());

    /* long strings with few differences, which are handled by the algorithm of Myers */
    for (const auto& pair : long_similar_pairs(s1, s2)) {
        validate_long_pair<uint8_t>(pair.first, pair.second);
        validate_long_pair<uint16_t>(pair.first, pair.second);
        validate_long_pair<uint32_t>(pair.first, pair.second);
    }

    return 0;
}
