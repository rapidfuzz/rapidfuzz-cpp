/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#include "../rapidfuzz_reference/LCSseq.hpp"
#include "fuzzing.hpp"
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/distance/LCSseq.hpp>
#include <stdexcept>
#include <string>

template <size_t MaxLen>
void validate_simd(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
#ifdef RAPIDFUZZ_SIMD
    size_t count = s1.size() / MaxLen + ((s1.size() % MaxLen) != 0);
    rapidfuzz::experimental::MultiLCSseqShort<MaxLen> scorer(count);

    std::vector<std::vector<uint8_t>> strings;

    for (auto it1 = s1.begin(); it1 != s1.end(); it1 += MaxLen) {
        if (std::distance(it1, s1.end()) < static_cast<ptrdiff_t>(MaxLen)) {
            strings.emplace_back(it1, s1.end());
            break;
        }
        else {
            strings.emplace_back(it1, it1 + MaxLen);
        }
    }

    for (const auto& s : strings)
        scorer.insert(s);

    std::vector<size_t> simd_results(scorer.result_count());
    scorer.similarity(&simd_results[0], simd_results.size(), s2);

    for (size_t i = 0; i < strings.size(); ++i) {
        size_t reference_score = rapidfuzz_reference::lcs_seq_similarity(strings[i], s2);
        if (reference_score != simd_results[i]) {
            print_seq("s1: ", s1);
            print_seq("s2: ", s2);
            throw std::logic_error(std::string("lcs distance using simd failed (score_cutoff = ") +
                                   std::string(", reference_score = ") + std::to_string(reference_score) +
                                   std::string(", score = ") + std::to_string(simd_results[i]) + ")");
        }
    }
#else
    (void)s1;
    (void)s2;
#endif
}

/* strings of any length. The chunks have different lengths, so the lanes do not end in the same block */
static void validate_simd_long(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
#ifdef RAPIDFUZZ_SIMD
    std::vector<std::vector<uint8_t>> strings = {s1};
    for (size_t len : {s1.size() / 2, s1.size() / 3, size_t(1)})
        strings.emplace_back(s1.begin(), s1.begin() + static_cast<ptrdiff_t>(len));

    rapidfuzz::experimental::MultiLCSseqLong scorer(strings.size());
    for (const auto& s : strings)
        scorer.insert(s);

    std::vector<size_t> simd_results(scorer.result_count());
    size_t reference_sim = rapidfuzz_reference::lcs_seq_similarity(s1, s2);
    for (size_t cutoff : {size_t(0), reference_sim / 2, reference_sim, reference_sim + 1}) {
        scorer.similarity(&simd_results[0], simd_results.size(), s2, cutoff);

        for (size_t i = 0; i < strings.size(); ++i) {
            size_t reference_score = rapidfuzz_reference::lcs_seq_similarity(strings[i], s2);
            if (reference_score < cutoff) reference_score = 0;
            if (reference_score != simd_results[i]) {
                print_seq("s1: ", strings[i]);
                print_seq("s2: ", s2);
                throw std::logic_error(std::string("lcs similarity using long simd failed (score_cutoff = ") +
                                       std::to_string(cutoff) + std::string(", reference_score = ") +
                                       std::to_string(reference_score) + std::string(", score = ") +
                                       std::to_string(simd_results[i]) + ")");
            }
        }
    }
#else
    (void)s1;
    (void)s2;
#endif
}

/* score cutoffs, for which the band fits into lanes of 8, 16 or 32 bit */
template <int MaxCutoff>
static void validate_simd_small_band(const std::vector<std::vector<uint8_t>>& strings,
                                     const std::vector<uint8_t>& s2)
{
#ifdef RAPIDFUZZ_SIMD
    size_t longest = 0;
    for (const auto& s : strings)
        longest = std::max(longest, s.size());

    rapidfuzz::experimental::MultiLCSseqSmallBand<MaxCutoff> scorer(strings.size(), longest);
    for (const auto& s : strings)
        scorer.insert(s);

    std::vector<size_t> simd_results(scorer.result_count());
    for (size_t cutoff : {size_t(0), size_t(1), size_t(MaxCutoff / 2), size_t(MaxCutoff)}) {
        scorer.distance(&simd_results[0], simd_results.size(), s2, cutoff);

        for (size_t i = 0; i < strings.size(); ++i) {
            size_t reference_score = std::max(strings[i].size(), s2.size()) -
                                     rapidfuzz_reference::lcs_seq_similarity(strings[i], s2);
            if (reference_score > cutoff) reference_score = cutoff + 1;
            if (reference_score != simd_results[i]) {
                print_seq("s1: ", strings[i]);
                print_seq("s2: ", s2);
                throw std::logic_error(
                    std::string("lcs distance using small band simd failed (score_cutoff = ") +
                    std::to_string(cutoff) + std::string(", reference_score = ") +
                    std::to_string(reference_score) + std::string(", score = ") +
                    std::to_string(simd_results[i]) + ")");
            }
        }
    }
#else
    (void)strings;
    (void)s2;
#endif
}

static void validate_simd_small_bands(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
    /* s2 without a few characters at different positions is always inside of the band */
    std::vector<std::vector<uint8_t>> strings = {s1, {}};
    for (size_t removed : {size_t(1), size_t(3), size_t(8), size_t(15)}) {
        std::vector<uint8_t> similar = s2;
        for (size_t i = 0; i < removed && !similar.empty(); ++i)
            similar.erase(similar.begin() +
                          static_cast<ptrdiff_t>((i * s1.size() + s1[i % s1.size()]) % similar.size()));
        strings.push_back(similar);
    }

    validate_simd_small_band<3>(strings, s2);
    validate_simd_small_band<7>(strings, s2);
    validate_simd_small_band<15>(strings, s2);
}

/*
 * Pointers to the same character type use the algorithm of Myers for long strings with few differences.
 * The iterator based API always uses the bit-parallel algorithms.
 */
template <typename CharT>
static void validate_long_pair(const std::vector<uint8_t>& narrow1, const std::vector<uint8_t>& narrow2)
{
    std::vector<CharT> s1 = widen<CharT>(narrow1);
    std::vector<CharT> s2 = widen<CharT>(narrow2);
    /* iterators of a deque are never converted to pointers, so they use the bit-parallel algorithms */
    std::deque<CharT> ref1(s1.begin(), s1.end());
    std::deque<CharT> ref2(s2.begin(), s2.end());
    size_t reference_sim = rapidfuzz::lcs_seq_similarity(ref1.begin(), ref1.end(), ref2.begin(), ref2.end());
    size_t maximum = s1.size() + s2.size();

    /* the cutoffs are given as distance to hit the cutoffs where the algorithm is used */
    for (size_t dist_cutoff : interesting_cutoffs(maximum - 2 * reference_sim, s1.size(), s2.size())) {
        size_t cutoff = maximum >= dist_cutoff ? (maximum - dist_cutoff + 1) / 2 : 0;
        size_t expected = reference_sim >= cutoff ? reference_sim : 0;
        size_t sim = rapidfuzz::lcs_seq_similarity(s1.data(), s1.data() + s1.size(), s2.data(),
                                                   s2.data() + s2.size(), cutoff);
        if (sim != expected) {
            print_seq("s1: ", s1);
            print_seq("s2: ", s2);
            throw std::logic_error(std::string("lcs similarity of pointers failed (score_cutoff = ") +
                                   std::to_string(cutoff) + std::string(", reference_score = ") +
                                   std::to_string(expected) + std::string(", score = ") +
                                   std::to_string(sim) + ")");
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::vector<uint8_t> s1, s2;
    if (!extract_strings(data, size, s1, s2)) {
        return 0;
    }

    if (s1.size() == 0) {
        return 0;
    }

    validate_simd<8>(s1, s2);
    validate_simd<16>(s1, s2);
    validate_simd<32>(s1, s2);
    validate_simd<64>(s1, s2);
    validate_simd_long(s1, s2);
    validate_simd_small_bands(s1, s2);

    /* long strings with few differences, which are handled by the algorithm of Myers */
    for (const auto& pair : long_similar_pairs(s1, s2)) {
        validate_long_pair<uint8_t>(pair.first, pair.second);
        validate_long_pair<uint16_t>(pair.first, pair.second);
        validate_long_pair<uint32_t>(pair.first, pair.second);
    }

    return 0;
}
