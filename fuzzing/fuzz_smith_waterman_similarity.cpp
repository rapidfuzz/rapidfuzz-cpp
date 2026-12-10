/* SPDX-License-Identifier: MIT */

#include "../rapidfuzz_reference/SmithWaterman.hpp"
#include "fuzzing.hpp"
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/distance/SmithWaterman.hpp>
#include <stdexcept>
#include <string>

void validate_similarity(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2,
                         rapidfuzz::SmithWatermanWeightTable weights)
{
    rapidfuzz_reference::SmithWatermanWeightTable reference_weights = {weights.match, weights.mismatch,
                                                                       weights.gap};
    size_t reference_sim = rapidfuzz_reference::smith_waterman_similarity(s1, s2, reference_weights);
    size_t sim = rapidfuzz::smith_waterman_similarity(s1, s2, weights);
    auto alignment = rapidfuzz::smith_waterman_alignment(s1, s2, weights);

    /* the aligned parts have to reach the score without the rest of the sequences */
    std::vector<uint8_t> part1(s1.begin() + static_cast<ptrdiff_t>(alignment.src_start),
                               s1.begin() + static_cast<ptrdiff_t>(alignment.src_end));
    std::vector<uint8_t> part2(s2.begin() + static_cast<ptrdiff_t>(alignment.dest_start),
                               s2.begin() + static_cast<ptrdiff_t>(alignment.dest_end));
    size_t part_sim = rapidfuzz_reference::smith_waterman_similarity(part1, part2, reference_weights);

    if (sim != reference_sim || alignment.score != reference_sim || part_sim != reference_sim) {
        print_seq("s1", s1);
        print_seq("s2", s2);
        throw std::logic_error(std::string("smith waterman similarity failed (reference_score = ") +
                               std::to_string(reference_sim) + std::string(", score = ") +
                               std::to_string(sim) + std::string(", alignment score = ") +
                               std::to_string(alignment.score) + std::string(", score of the parts = ") +
                               std::to_string(part_sim) + ")");
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::vector<uint8_t> s1, s2;
    if (!extract_strings(data, size, s1, s2)) return 0;

    validate_similarity(s1, s2, {1, -1, -1});
    validate_similarity(s1, s2, {5, -4, -3});
    validate_similarity(s1, s2, {1, 0, 0});

    return 0;
}
