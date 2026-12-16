/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#include "../rapidfuzz_reference/Levenshtein.hpp"
#include "fuzzing.hpp"
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/distance/Levenshtein.hpp>
#include <stdexcept>
#include <string>

template <size_t MaxLen>
void validate_simd(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
#ifdef RAPIDFUZZ_SIMD
    size_t count = s1.size() / MaxLen + ((s1.size() % MaxLen) != 0);
    if (count == 0) return;

    rapidfuzz::experimental::MultiLevenshteinShort<MaxLen> scorer(count);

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
    scorer.distance(&simd_results[0], simd_results.size(), s2);

    for (size_t i = 0; i < strings.size(); ++i) {
        size_t reference_score = rapidfuzz_reference::levenshtein_distance(strings[i], s2);
        if (reference_score != simd_results[i]) {
            print_seq("s1: ", strings[i]);
            print_seq("s2: ", s2);
            throw std::logic_error(std::string("levenshtein distance using simd failed (reference_score = ") +
                                   std::to_string(reference_score) + std::string(", score = ") +
                                   std::to_string(simd_results[i]) + std::string(", i = ") +
                                   std::to_string(i) + ")");
        }
    }
#else
    (void)s1;
    (void)s2;
#endif
}

static void validate_simd_long(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
#ifdef RAPIDFUZZ_SIMD
    static const size_t chunk_lens[] = {64, 65, 1, 130, 63, 200, 127, 128, 0, 192};

    std::vector<std::vector<uint8_t>> strings;
    size_t longest = 0;
    size_t pos = 0;
    for (size_t i = 0; pos < s1.size(); ++i) {
        size_t len = std::min(chunk_lens[i % (sizeof(chunk_lens) / sizeof(chunk_lens[0]))], s1.size() - pos);
        strings.emplace_back(s1.begin() + static_cast<ptrdiff_t>(pos),
                             s1.begin() + static_cast<ptrdiff_t>(pos + len));
        longest = std::max(longest, len);
        pos += len;
    }
    if (strings.empty()) return;

    rapidfuzz::experimental::MultiLevenshteinLong scorer(strings.size(), longest);
    for (const auto& s : strings)
        scorer.insert(s);

    std::vector<size_t> results(scorer.result_count());
    size_t max = std::numeric_limits<size_t>::max();
    for (size_t cutoff : {max, size_t(0), size_t(5), size_t(40), s2.size() / 2}) {
        scorer.distance(&results[0], results.size(), s2, cutoff);
        for (size_t i = 0; i < strings.size(); ++i) {
            size_t expected = rapidfuzz::levenshtein_distance(strings[i], s2, {1, 1, 1}, cutoff);
            if (expected != results[i]) {
                print_seq("s1: ", strings[i]);
                print_seq("s2: ", s2);
                throw std::logic_error(
                    std::string("levenshtein distance using blockwise simd failed (score_cutoff = ") +
                    std::to_string(cutoff) + std::string(", reference_score = ") + std::to_string(expected) +
                    std::string(", score = ") + std::to_string(results[i]) + std::string(", i = ") +
                    std::to_string(i) + ")");
            }
        }
    }
#else
    (void)s1;
    (void)s2;
#endif
}

void validate_distance(size_t reference_dist, const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2,
                       size_t score_cutoff)
{
    if (reference_dist > score_cutoff) reference_dist = score_cutoff + 1;

    auto dist = rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, score_cutoff);
    if (dist != reference_dist) {
        print_seq("s1: ", s1);
        print_seq("s2: ", s2);
        throw std::logic_error(std::string("levenshtein distance failed (score_cutoff = ") +
                               std::to_string(score_cutoff) + std::string(", reference_score = ") +
                               std::to_string(reference_dist) + std::string(", score = ") +
                               std::to_string(dist) + ")");
    }
}

/* validates a pair for the boundary cutoffs and a dense range of small cutoffs, in both directions */
static void validate_pair(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2, bool dense)
{
    size_t reference_dist = rapidfuzz_reference::levenshtein_distance(s1, s2);

    for (size_t cutoff : interesting_cutoffs(reference_dist, s1.size(), s2.size())) {
        validate_distance(reference_dist, s1, s2, cutoff);
        /* the distance is symmetric */
        validate_distance(reference_dist, s2, s1, cutoff);
    }

    /* mbleven (< 4), small band, and banded implementation */
    if (dense) {
        for (size_t cutoff = 12; cutoff < 40; ++cutoff)
            validate_distance(reference_dist, s1, s2, cutoff);
    }

    validate_simd<8>(s1, s2);
    validate_simd<16>(s1, s2);
    validate_simd<32>(s1, s2);
    validate_simd<64>(s1, s2);
    validate_simd_long(s1, s2);
}

static void validate_all_alphabets(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2,
                                   bool dense = false)
{
    validate_pair(s1, s2, dense);
    for (uint8_t alphabet : {2, 3, 5})
        validate_pair(reduce_alphabet(s1, alphabet), reduce_alphabet(s2, alphabet), false);
}

/*
 * Pointers to the same character type use the diagonal transition algorithm for long strings with few
 * differences. The iterator based API always uses the bit-parallel algorithms, which are validated against
 * the reference implementation for shorter strings above.
 */
template <typename CharT>
static void validate_long_pair(const std::vector<uint8_t>& narrow1, const std::vector<uint8_t>& narrow2)
{
    std::vector<CharT> s1 = widen<CharT>(narrow1);
    std::vector<CharT> s2 = widen<CharT>(narrow2);
    /* iterators of a deque are never converted to pointers, so they use the bit-parallel algorithms */
    std::deque<CharT> ref1(s1.begin(), s1.end());
    std::deque<CharT> ref2(s2.begin(), s2.end());
    size_t reference_dist =
        rapidfuzz::levenshtein_distance(ref1.begin(), ref1.end(), ref2.begin(), ref2.end());

    for (size_t cutoff : interesting_cutoffs(reference_dist, s1.size(), s2.size())) {
        size_t expected = reference_dist <= cutoff ? reference_dist : cutoff + 1;
        size_t dist = rapidfuzz::levenshtein_distance(s1.data(), s1.data() + s1.size(), s2.data(),
                                                      s2.data() + s2.size(), {1, 1, 1}, cutoff);
        if (dist != expected) {
            print_seq("s1: ", s1);
            print_seq("s2: ", s2);
            throw std::logic_error(std::string("levenshtein distance of pointers failed (score_cutoff = ") +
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

    /* independent strings */
    validate_all_alphabets(s1, s2, true);

    /* similar strings: s2 is used as edit script for s1, so the distance is small and the banded
     * implementations are exercised with cutoffs close to the real distance */
    validate_all_alphabets(s1, apply_edits(s1, s2));

    /* few edits, mostly transpositions: narrow bands with the real distance as cutoff */
    validate_all_alphabets(s1, apply_few_edits(s1, s2));

    /* long strings with few differences, which are handled by the diagonal transition algorithm */
    for (const auto& pair : long_similar_pairs(s1, s2)) {
        validate_long_pair<uint8_t>(pair.first, pair.second);
        validate_long_pair<uint16_t>(pair.first, pair.second);
        validate_long_pair<uint32_t>(pair.first, pair.second);
        validate_simd_long(pair.first, pair.second);
    }

    return 0;
}
