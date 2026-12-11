/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#include "../rapidfuzz_reference/OSA.hpp"
#include "fuzzing.hpp"
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/distance/OSA.hpp>
#include <stdexcept>
#include <string>

static void validate_distance(size_t reference_dist, const std::vector<uint8_t>& s1,
                              const std::vector<uint8_t>& s2, size_t score_cutoff)
{
    if (reference_dist > score_cutoff) reference_dist = score_cutoff + 1;

    auto dist = rapidfuzz::osa_distance(s1, s2, score_cutoff);
    if (dist != reference_dist) {
        print_seq("s1", s1);
        print_seq("s2", s2);
        throw std::logic_error(std::string("osa distance failed (score_cutoff = ") +
                               std::to_string(score_cutoff) + std::string(", reference_score = ") +
                               std::to_string(reference_dist) + std::string(", score = ") +
                               std::to_string(dist) + ")");
    }
}

/* validates a pair for the boundary cutoffs and a dense range of small cutoffs, in both directions */
static void validate_pair(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2, bool dense)
{
    size_t reference_dist = rapidfuzz_reference::osa_distance(s1, s2);

    for (size_t cutoff : interesting_cutoffs(reference_dist, s1.size(), s2.size())) {
        validate_distance(reference_dist, s1, s2, cutoff);
        /* the distance is symmetric */
        validate_distance(reference_dist, s2, s1, cutoff);
    }

    if (dense) {
        /* covers the switch between the single word band (2 * cutoff + 1 <= 64) and the blockwise band */
        for (size_t cutoff = 12; cutoff < 40; ++cutoff)
            validate_distance(reference_dist, s1, s2, cutoff);
    }
}

/* validates the raw pair, small alphabet versions of it (many repeated characters and transpositions) */
static void validate_all_alphabets(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2,
                                   bool dense = false)
{
    validate_pair(s1, s2, dense);
    for (uint8_t alphabet : {2, 3, 5})
        validate_pair(reduce_alphabet(s1, alphabet), reduce_alphabet(s2, alphabet), false);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::vector<uint8_t> s1, s2;
    if (!extract_strings(data, size, s1, s2)) return 0;

    /* independent strings */
    validate_all_alphabets(s1, s2, true);

    /* similar strings: s2 is used as edit script for s1, so the distance is small and transpositions with
     * intermediate edits are common. This is where the Ukkonen band matters. */
    validate_all_alphabets(s1, apply_edits(s1, s2));

    /* few edits, mostly transpositions: narrow bands with the real distance as cutoff */
    validate_all_alphabets(s1, apply_few_edits(s1, s2));

    /* long sequences (> 64 characters use the banded bit-parallel implementations), the (quadratic)
     * reference is only used on a few cutoffs to keep this fast */
    for (unsigned int i = 2; i < 7; ++i) {
        std::vector<uint8_t> s1_ = vec_multiply(s1, pow<size_t>(2, i));
        std::vector<uint8_t> s2_ = vec_multiply(apply_edits(s1, s2), pow<size_t>(2, i));

        if (s1_.size() > 1500 || s2_.size() > 1500) break;

        size_t reference_dist = rapidfuzz_reference::osa_distance(s1_, s2_);
        for (size_t cutoff : {reference_dist, reference_dist + 1, reference_dist ? reference_dist - 1 : 0,
                              size_t(16), size_t(31), size_t(32), size_t(64),
                              std::numeric_limits<size_t>::max()}) {
            validate_distance(reference_dist, s1_, s2_, cutoff);
            validate_distance(reference_dist, s2_, s1_, cutoff);
        }
    }

    return 0;
}
