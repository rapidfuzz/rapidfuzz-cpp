#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <deque>
#include <random>
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/details/types.hpp>
#include <rapidfuzz/distance/Levenshtein.hpp>
#include <string>
#include <vector>

#include "examples/ocr.hpp"
#include "examples/pythonLevenshteinIssue9.hpp"
#include <rapidfuzz/distance.hpp>

#include "../common.hpp"
#include "similar_strings.hpp"

using Catch::Matchers::WithinAbs;

template <typename Sentence1, typename Sentence2>
size_t levenshtein_distance(const Sentence1& s1, const Sentence2& s2,
                            rapidfuzz::LevenshteinWeightTable weights = {1, 1, 1},
                            size_t max = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::levenshtein_distance(s1, s2, weights, max);
    size_t res2 = rapidfuzz::levenshtein_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), weights, max);
    size_t res3 = rapidfuzz::levenshtein_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                  make_bidir(s2.begin()), make_bidir(s2.end()), weights, max);
    rapidfuzz::CachedLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    size_t res4 = scorer.distance(s2, max);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (weights.delete_cost == 1 && weights.insert_cost == 1 && weights.replace_cost == 1 && s1.size() <= 64)
    {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiLevenshteinShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiLevenshteinShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiLevenshteinShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiLevenshteinShort<64> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
    }
#endif
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    return res1;
}

template <typename Sentence1, typename Sentence2>
double levenshtein_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                         rapidfuzz::LevenshteinWeightTable weights = {1, 1, 1},
                                         double score_cutoff = 0.0)
{
    double res1 = rapidfuzz::levenshtein_normalized_similarity(s1, s2, weights, score_cutoff);
    double res2 = rapidfuzz::levenshtein_normalized_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(),
                                                               weights, score_cutoff);
    double res3 = rapidfuzz::levenshtein_normalized_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                               make_bidir(s2.begin()), make_bidir(s2.end()),
                                                               weights, score_cutoff);
    rapidfuzz::CachedLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    double res4 = scorer.normalized_similarity(s2, score_cutoff);
    double res5 = scorer.normalized_similarity(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

TEST_CASE("Levenshtein")
{
    std::string empty = "";
    std::string test = "aaaa";
    std::wstring no_suffix = L"aaa";
    std::string no_suffix2 = "aaab";
    std::string swapped1 = "abaa";
    std::string swapped2 = "baaa";
    std::string replace_all = "bbbb";

    SECTION("levenshtein calculates empty sequence")
    {
        REQUIRE(levenshtein_distance(empty, empty) == 0);
        REQUIRE(levenshtein_distance(test, empty) == 4);
        REQUIRE(levenshtein_distance(empty, test) == 4);
    }

    SECTION("levenshtein calculates correct distances")
    {
        REQUIRE(levenshtein_distance(test, test) == 0);
        REQUIRE(levenshtein_distance(test, no_suffix) == 1);
        REQUIRE(levenshtein_distance(swapped1, swapped2) == 2);
        REQUIRE(levenshtein_distance(test, no_suffix2) == 1);
        REQUIRE(levenshtein_distance(test, replace_all) == 4);
    }

    SECTION("weighted levenshtein calculates correct distances")
    {
        REQUIRE(levenshtein_distance(test, test, {1, 1, 2}) == 0);
        REQUIRE(levenshtein_distance(test, no_suffix, {1, 1, 2}) == 1);
        REQUIRE(levenshtein_distance(swapped1, swapped2, {1, 1, 2}) == 2);
        REQUIRE(levenshtein_distance(test, no_suffix2, {1, 1, 2}) == 2);
        REQUIRE(levenshtein_distance(test, replace_all, {1, 1, 2}) == 8);
    }

    SECTION("weighted levenshtein calculates correct ratios")
    {
        REQUIRE(levenshtein_normalized_similarity(test, test, {1, 1, 2}) == 1.0);
        REQUIRE_THAT(levenshtein_normalized_similarity(test, no_suffix, {1, 1, 2}),
                     WithinAbs(0.8571, 0.0001));
        REQUIRE_THAT(levenshtein_normalized_similarity(swapped1, swapped2, {1, 1, 2}),
                     WithinAbs(0.75, 0.0001));
        REQUIRE_THAT(levenshtein_normalized_similarity(test, no_suffix2, {1, 1, 2}), WithinAbs(0.75, 0.0001));
        REQUIRE(levenshtein_normalized_similarity(test, replace_all, {1, 1, 2}) == 0.0);
    }

    SECTION("test mbleven implementation")
    {
        std::string a = "South Korea";
        std::string b = "North Korea";
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 4) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 3) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 2) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 1) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 0) == 1);

        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 4) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 3) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 2) == 3);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 1) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 0) == 1);

        a = "aabc";
        b = "cccd";
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 4) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 3) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 2) == 3);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 1) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 1}, 0) == 1);

        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}) == 6);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 6) == 6);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 5) == 6);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 4) == 5);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 3) == 4);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 2) == 3);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 1) == 2);
        REQUIRE(levenshtein_distance(a, b, {1, 1, 2}, 0) == 1);
    }

    SECTION("test banded implementation")
    {
        {
            std::string s1 = "kkkkbbbbfkkkkkkibfkkkafakkfekgkkkkkkkkkkbdbbddddddddddafkkkekkkhkk";
            std::string s2 = "khddddddddkkkkdgkdikkccccckcckkkekkkkdddddddddddafkkhckkkkkdckkkcc";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 36);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 31) == 32);
        }

        {
            std::string s1 = "ccddcddddddddddddddddddddddddddddddddddddddddddddddddddddaaaaaaaaaaa";
            std::string s2 = "aaaaaaaaaaaaaadddddddddbddddddddddddddddddddddddddddddddddbddddddddd";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 26);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 31) == 26);
        }

        {
            std::string s1 = "accccccccccaaaaaaaccccccccccccccccccccccccccccccacccccccccccccccccccccccccccccc"
                             "ccccccccccccccccccccaaaaaaaaaaaaacccccccccccccccccccccc";
            std::string s2 = "ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"
                             "ccccccccccccccccccccccccccccccccccccbcccb";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 24);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 25) == 24);
        }

        {
            std::string s1 = "miiiiiiiiiiliiiiiiibghiiaaaaaaaaaaaaaaacccfccccedddaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                             "aaaaaaaaaaaaa";
            std::string s2 =
                "aaaaaaajaaaaaaaabghiiaaaaaaaaaaaaaaacccfccccedddaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaajjdim";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 27);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 27) == 27);
        }

        {
            std::string s1 = "lllllfllllllllllllllllllllllllllllllllllllllllllllllllglllllilldcaaaaaaaaaaaaaa"
                             "aaaaadbbllllllllllhllllllllllllllllllllllllllgl";
            std::string s2 = "aaaaaaaaaaaaaadbbllllllllllllllelllllllllllllllllllllllllllllllglllllilldcaaaaa"
                             "aaaaaaaaaaaaaadbbllllllllllllllellllllllllllllhlllllllllill";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 23);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 27) == 23);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 28) == 23);
        }

        {
            std::string s1 = "llccacaaaaaaaaaccccccccccccccccddffaccccaccecccggggclallhcccccljif";
            std::string s2 = "bddcbllllllbcccccccccccccccccddffccccccccebcccggggclbllhcccccljifbddcccccc";
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 27);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 27) == 27);
            REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 28) == 27);
        }
    }
}

TEST_CASE("Levenshtein_editops")
{
    std::string s = "Lorem ipsum.";
    std::string d = "XYZLorem ABC iPsum";

    rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s, d);
    REQUIRE(d == ops.apply<std::basic_string<char>>(s, d));
    REQUIRE(ops.get_src_len() == s.size());
    REQUIRE(ops.get_dest_len() == d.size());
}

TEST_CASE("Levenshtein_editops[weights]")
{
    /* the cost of the alignment has to be the weighted distance, and applying it has to give s2 */
    auto cost = [](const rapidfuzz::Editops& ops, rapidfuzz::LevenshteinWeightTable w) {
        size_t total = 0;
        for (const auto& op : ops) {
            if (op.type == rapidfuzz::EditType::Insert)
                total += w.insert_cost;
            else if (op.type == rapidfuzz::EditType::Delete)
                total += w.delete_cost;
            else if (op.type == rapidfuzz::EditType::Replace)
                total += w.replace_cost;
        }
        return total;
    };

    std::mt19937 gen(42);
    std::uniform_int_distribution<size_t> len_dist(0, 12);
    std::uniform_int_distribution<size_t> char_dist(0, 3);
    std::uniform_int_distribution<size_t> weight_dist(0, 5);

    for (int iter = 0; iter < 3000; ++iter) {
        std::string s1, s2;
        for (size_t i = len_dist(gen); i; --i)
            s1.push_back(static_cast<char>('a' + char_dist(gen)));
        for (size_t i = len_dist(gen); i; --i)
            s2.push_back(static_cast<char>('a' + char_dist(gen)));
        rapidfuzz::LevenshteinWeightTable w = {weight_dist(gen), weight_dist(gen), weight_dist(gen)};

        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2, w);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
        REQUIRE(ops.get_src_len() == s1.size());
        REQUIRE(ops.get_dest_len() == s2.size());
        REQUIRE(cost(ops, w) == rapidfuzz::levenshtein_distance(s1, s2, w));
    }
}

TEST_CASE("Levenshtein_find_hirschberg_pos")
{
    {
        std::string s1 = str_multiply(std::string("abb"), 2);
        std::string s2 = str_multiply(std::string("ccccca"), 2);

        auto hpos = rapidfuzz::detail::find_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                           rapidfuzz::detail::make_range(s2));
        REQUIRE(hpos.left_score == 5);
        REQUIRE(hpos.right_score == 6);
        REQUIRE(hpos.s2_mid == 6);
        REQUIRE(hpos.s1_mid == 1);
    }

    {
        std::string s1 = str_multiply(std::string("abb"), 8 * 64);
        std::string s2 = str_multiply(std::string("ccccca"), 8 * 64);

        auto hpos = rapidfuzz::detail::find_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                           rapidfuzz::detail::make_range(s2));
        REQUIRE(hpos.left_score == 1280);
        REQUIRE(hpos.right_score == 1281);
        REQUIRE(hpos.s2_mid == 1536);
        REQUIRE(hpos.s1_mid == 766);
    }

    {
        std::string s1 = "aaaa";
        std::string s2 = "bbbbbbaaaa";

        auto hpos = rapidfuzz::detail::find_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                           rapidfuzz::detail::make_range(s2));
        REQUIRE(hpos.left_score == 5);
        REQUIRE(hpos.right_score == 1);
        REQUIRE(hpos.s2_mid == 5);
        REQUIRE(hpos.s1_mid == 0);
    }
}

TEST_CASE("Levenshtein_blockwise")
{
    {
        std::string s1 = str_multiply(std::string("a"), 128);
        std::string s2 = str_multiply(std::string("b"), 128);
        REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}) == 128);
    }
}

TEST_CASE("Levenshtein_editops[fuzzing_regressions]")
{
    /* Test regressions of bugs found through fuzzing */
    {
        std::string s1 = "b";
        std::string s2 = "aaaaaaaaaaaaaaaabbaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
    }

    {
        std::string s1 = "aa";
        std::string s2 = "abb";
        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
    }

    {
        std::string s1 = str_multiply(std::string("abb"), 8 * 64);
        std::string s2 = str_multiply(std::string("ccccca"), 8 * 64);
        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
    }
}

TEST_CASE("Levenshtein[mixed character widths do not alias]")
{
    /* A character of a wider s2 must never match a character of a narrower s1, which only equals its low
     * bits (e.g. U+24E46 vs U+4E46). The small band kernel used to truncate s2 to the type of s1, which
     * made the distance too small and made levenshtein_editops write out of bounds. */
    std::vector<uint16_t> s1(2100, 0x4E46);
    std::vector<uint32_t> s1_wide(s1.begin(), s1.end());
    std::vector<uint32_t> s2(2100, 0x24E46);

    SECTION("distance with score_cutoff")
    {
        for (size_t cutoff : {4U, 10U, 31U, 64U})
            REQUIRE(rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, cutoff) == cutoff + 1);
    }

    SECTION("editops")
    {
        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2);
        REQUIRE(ops.size() == rapidfuzz::levenshtein_distance(s1_wide, s2));
        REQUIRE(s2 == ops.apply<std::vector<uint32_t>>(s1, s2));
    }

    SECTION("editops with few edits")
    {
        /* mostly equal strings with sparse aliasing characters, so the banded kernel is used */
        std::vector<uint16_t> a;
        std::vector<uint32_t> a_wide, b;
        for (size_t i = 0; i < 2100; ++i) {
            uint32_t c = 0x4E00 + static_cast<uint32_t>((i * 7) % 13);
            a.push_back(static_cast<uint16_t>(c));
            a_wide.push_back(c);
            b.push_back(i % 50 == 0 ? c | 0x20000 : c);
        }
        rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(a, b);
        REQUIRE(ops.size() == rapidfuzz::levenshtein_distance(a_wide, b));
        REQUIRE(b == ops.apply<std::vector<uint32_t>>(a, b));
    }
}

TEST_CASE("Levenshtein_editops[score_hint with a tiny string]")
{
    /* A score_hint much smaller than the distance is only a guess, which has to be corrected. This must work
     * when one of the strings is too short for Hirschbergs algorithm, e.g. when s1 is empty. */
    auto check = [](const std::string& s1, const std::string& s2) {
        size_t dist = rapidfuzz::levenshtein_distance(s1, s2);
        for (size_t score_hint : {size_t(0), size_t(31), size_t(64), dist ? dist - 1 : 0, dist}) {
            rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops(s1, s2, {1, 1, 1}, score_hint);
            REQUIRE(ops.size() == dist);
            REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
        }
    };

    /* input of the fuzzer crash: an empty s1 and "\x00\x14" repeated 1024 times */
    std::string long_str = str_multiply(std::string("\x00\x14", 2), 1024);
    check("", long_str);
    check(long_str, "");

    /* one or a few characters (but fewer than 65) against a long string */
    for (const std::string& tiny : {std::string("a"), std::string("ab"), std::string(64, 'a')}) {
        std::string s = str_multiply(std::string("abcdefg"), 400);
        check(tiny, s);
        check(s, tiny);
    }

    /* more than 64 characters, but fewer than 10 in the other string */
    {
        std::string s = str_multiply(std::string("abcdefg"), 400);
        check(std::string("abcdefghi"), s);
        check(s, std::string("abcdefghi"));
    }
}

TEST_CASE("Levenshtein small band")
{
    {
        std::string s1 =
            "kevZLemllleyOT1UNTKWeSOYYRKWKWeBGNWKXHK05RQKWZTMeHK2UMKTie3YKRRYKe3OINeJOKcc1OKJKWeKWNKHROINkevZ"
            "LemllleyOT1UNTKWeSOYYRKWKWeBGNWKXHK05RQKWZTMeHK2UMKTie3YKRRYKe3OINeJOKccFGNReJKWeyNK3INROK4KTJKT"
            "emumqdmumteGZLemqirniemumqdmunleGZLemuitleMKMKTemuinleOTeJKTccFGNReJKWeyNK3INROK4KTJKTemumqdmumt"
            "eGZLemqirniemumqdmunleGZLemuitleMKMKTemuinleOTeJKTccJWKOeRKY2YKTezWOKJKTXPGNWKTkexZWINeWOINYKWRO"
            "INKTeEVWZINe1ZWJKTemumqdmlmtersoeyNKTeMKjccJWKOeRKY2YKTezWOKJKTXPGNWKTkexZWINeWOINYKWROINKTeEVWZ"
            "INe1ZWJKTemumqdmlmtersoeyNKTeMKjcc3INOKJKTieJkeOkesinleGZLePKemllieOTeJKWeMRKOINKTeFKOYeTKZeKOTM"
            "KMGTMKTKeyNKTiemumueGRRKOTcc3INOKJKTieJkeOkesinleGZLePKemllieOTeJKWeMRKOINKTeFKOYeTKZeKOTMKMGTMK"
            "TKeyNKTiemumueGRRKOTccoqueaetinfeMKMKTesinfegmummdmumohkccoqueaetinfeMKMKTesinfegmummdmumohkccyO"
            "TKTeWKINYeKWNKHROINKTeD6IQMGTMeKWLZNWeJOKeFGNReJKWeAKHUWKTKTkewKYWZMe3OKccyOTKTeWKINYeKWNKHROINK"
            "TeD6IQMGTMeKWLZNWeJOKeFGNReJKWeAKHUWKTKTkewKYWZMe3OKccmumqeTUINeqsoueZTJeHROKHe3OKe3USOYeTZWeZSe"
            "mspeNOTYKWeJKWemumoeMKSKRJKYKTeFGNReJKWeAKjccmumqeTUINeqsoueZTJeHROKHe3OKe3USOYeTZWeZSemspeNOTYK"
            "WeJKWemumoeMKSKRJKYKTeFGNReJKWeAKjccHUWKTKTe2ZW6IQie3Ue3GTQe3OKegmumqheGZLeprsqiegmumrheGZLeosnm"
            "eZTJegmumsheMGWeGZLeomuoieZSeJGTTccHUWKTKTe2ZW6IQie3Ue3GTQe3OKegmumqheGZLeprsqiegmumrheGZLeosnme"
            "ZTJegmumsheMGWeGZLeomuoieZSeJGTTccxOKeCKYNUJKe2ZWeyWWKINTZTMeJOK3KWeFOLLKWeZTJeJOKeFO33KWTe3KRH3"
            "YeLOTJKTie3OINeOTeJKWeOSeCGOjccxOKeCKYNUJKe2ZWeyWWKINTZTMeJOK3KWeFOLLKWeZTJeJOKeFO33KWTe3KRH3YeL"
            "OTJKTie3OINeOTeJKWeOSeCGOjccNKLYemunmeJKW";
        std::string s2 =
            "ievZLemllleyOT1UNTKWeSOYYRKWKWeBGNWKXHK05RQKWZTMeHK2UMKTie3YKRRYKe3OINeJOKcc1OKJKWeKWNKHROINkev"
            "LemllleyOT1UNTKWeSOYYRKWKWeBGNWKXHK05RQKWZTMeHK2UMKTie3YKRRYKe3OINeJOKccNReJKWeyNK3INROK4KTJKTem"
            "umqdjmumteGZLemqirniemumqdjmunleGZLemuitleMKMKTemuinleOTeJKTccFGNReJKWeyNK3INROK4KTJKTemumqmumte"
            "GZLemqirniemumqdmunleGZLemuitleMKMKTemuinleOTeJKTccJWKOeRKY2YKTkzWOKJKTXPGNWKTkexZWINeWOINYKWROI"
            "NKTeEVWZINe1ZWJKTemumqjmlmtersoeyNKTeMKjccJWKOeRKY2YKTezWOKJKTXPGNWKTkexZWINeWOINYKWROINKTeEVWZI"
            "Ne1ZWJKTemumqmlmtersoeyNKTeMKdccINOKJKTieJkeOkesinleGZLePKemllieOTeJKWeMRKOINKTeFKOYeTKZeKOTMKMG"
            "TMKTKeyNKTiemumueGRRKOTcc3INOKJKTieJkeOkesinleGZLePKemllieOTeJKWeMRKOINKTeFKOYeTKZeKOTMKMGTMKTKe"
            "yNKTiemumueGRRKOTccoqueEetinefeMKMKTesinbegmummdmumohkccoqueEetineseMKMKTesinfegmummdjemumohkccy"
            "OTKTeWKINYebWNKHROINKTeD6IQMGTMeKWLZNWeJOKeFGNReJKWeAKHUWKTKTkewKYWZMe3OKccyOTKTeWKINYeKWNKHROIN"
            "KTeD6IQMGTMeKWLZNWeJOKeFGNReJKWeAKHUWKTKTkewKYWZMe3OKccumqeTUINeqsoueZTJeVROKHe3OKe3USOYeTZWeZSe"
            "mspeNOTYKWeJKWemumoeMKSKRJKYKTeFGNReJKWeAKdccmumqeTUINeqsoueZTJeHROKHe3OKe3USOYeTZWeZSemspeNOTYK"
            "WeJKWemumoeMKSKRJKYKTeFGNReJKWeAKdccHUWKTKTe2ZW6IQie3Ue3GTQe3OKegmuhmqheGZLeprsqiegmumrheGZLeosn"
            "meZTJegmumsheMGWeGZLeqmuoieZSeJGTTccHUWKTKTe2ZW6IQie3Ue3GTQe3OKegmumqheGZLeprsqiegmumrheGZLeosnm"
            "eZTJegmumsheMGWeGZLeomuoieZSeJGTTccxOKeCKYNUJKe2ZWeyWWKINTZTMeJOK3KWeFOLLKWeZTJeJOKeFO33KWTe3KRH"
            "3YeLOTJKTie3OINeOTeJKWeOSeCGOjccxOKeCKYNUJKe2ZWeyWWKINTZTMeJOK3KWeFOLLKWeZTJeJOKeFO33KWTe3KRH3Ye"
            "LOTJKTie3OINeOTeJKWeOSeCGOdccNKLYemunmeJKWk";

        rapidfuzz::Editops ops1;
        rapidfuzz::detail::levenshtein_align(ops1, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2));
        REQUIRE(s2 == ops1.apply<std::basic_string<char>>(s1, s2));
        rapidfuzz::Editops ops2;
        rapidfuzz::detail::levenshtein_align(ops2, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2), ops1.size());
        REQUIRE(ops1 == ops2);
    }

    {
        std::string s1 =
            "GdFGRdyKGTGRfdVPNdkmhdwUMKdjpjnccXUdGRTGKMGOhdsUREJdFKGdrUOFGSRCTSVGRPRFOUOIdeXUNdzEJUTXGdFGRdyK"
            "GTGRfdVPNdkmhdwUMKdjpjnccKOdAGRDKOFUOIdNKTdFGNdtRMCZdFGSdyKOKYTGRSdFGSdvOOGROdVPNdlihdqUIUYTdjpj"
            "ndUOFdFGRdyKGTGRaccKOdAGRDKOFUOIdNKTdFGNdtRMCZdFGSdyKOKYTGRSdFGSdvOOGROdVPNdlihdqUIUYTdjpjndUOFd"
            "FGRdyKGTGRaccYEJUTXVGRPRFOUOIdeVPNdklhdzGQTGNDGRdjpjofdWURFGdFCSdtKOKIUOISCNTdHGROGRdGRN0EJTKITg"
            "dCUHccYEJUTXVGRPRFOUOIdeVPNdklhdzGQTGNDGRdjpjofdWURFGdFCSdtKOKIUOISCNTdHGROGRdGRN0EJTKITgdCUHccq"
            "ORUHGOdGKOGSdyKGTGRSd2DGRdFKGdBKRLYCNLGKTdGKOGRdx2OFKIUOIdFGSdAGRNKGTGRSgd2DGRdFKGccqORUHGOdGKOG"
            "SdyKGTGRSd2DGRdFKGdBKRLYCNLGKTdGKOGRdx2OFKIUOIdFGSdAGRNKGTGRSgd2DGRdFKGccuPRTYGTXUOIdFGSdyKGTVGR"
            "J0MTOKYYGSgdCUEJdWGOOdLGKOGdx2OFKIUOIdVPRMKGITgdDKSdXURdsCUGRdGKOGSccuPRTYGTXUOIdFGSdyKGTVGRJ0MT"
            "OKYYGSgdCUEJdWGOOdLGKOGdx2OFKIUOIdVPRMKGITgdDKSdXURdsCUGRdGKOGSccwCJRGSdYPWKGd2DGRdGKOGdtRJ1JUOI"
            "dFGSdyKGTXKOYGSdeKNduCMMGdFGRduPRTYGTXUOIfdXUdDGSTKNNGOgccwCJRGSdYPWKGd2DGRdGKOGdtRJ1JUOIdFGSdyK"
            "GTXKOYGSdeKNduCMMGdFGRduPRTYGTXUOIfdXUdDGSTKNNGOgccCUHdqORUHGOdGKOGSdAGRNKGTGRSdGKOGOdNKTdGKOGNd"
            "OGUGOdyKGTGRdCDIGYEJMPYYGOGOdyKGTVGRTRCIgccCUHdqORUHGOdGKOGSdAGRNKGTGRSdGKOGOdNKTdGKOGNdOGUGOdyK"
            "GTGRdCDIGYEJMPYYGOGOdyKGTVGRTRCIgccFGYYGOdtRH2MMUOIdVPOdGKOGRdtOTYEJGKFUOId2DGRdFKGdFRGKdGDGOdIG"
            "OCOOTGOdu0MMGdPFGRdVPRdGKOGNccFGYYGOdtRH2MMUOIdVPOdGKOGRdtOTYEJGKFUOId2DGRdFKGdFRGKdGDGOdIGOCOOT"
            "GOdu0MMGdPFGRdVPRdGKOGNccAGRIMGKEJdVPRdFGNdyKGTGKOKIUOISCNTdIGTRPHHGOdWKRFgdNKTdR2ELWKRLGOFGRdxR"
            "CHTdCUHXUJGDGOhccAGRIMGKEJdVPRdFGNdyKGTGKOKIUOISCNTdIGTRPHHGOdWKRFgdNKTdR2ELWKRLGOFGRdxRCHTdCUHX"
            "UJGDGOhccu";
        std::string s2 =
            "SdFGRdyKGTGRfdFPNdkmhdwUMKdjpjndVccXUdGRTGKMGOhdsUREJdFKGdrUOFGSRCTSVGRPRFOUOIdeXUNdzEJUTXGdFGRd"
            "yKGTGRfdVPNdkmhdwUMKdjpjnccbzGRDKOFUOIdNKTdFGNdtRMCZdFGSdyKOKYTGRSdFGSdvOOGROdVPNdlihdqUIUYTdjpj"
            "ndUOFdFGRdyKGTGRbccKOdAGRDKOFUOIdNKTdFGNdtRMCZdFGSdyKOKYTGRSdFGSdvOOGROdVPNdlihdqUIUYTdjpjndUOFd"
            "FGRdyKGTGRbccYEJUTXVGRPRFOUOIdeVPNdklhdzGQTGNDGRdjpjofdWURFGdFCSdtKOKIUOISCNTdHGROGRdGRN0EJTKITg"
            "dCUHccYEJUTXVGRPRFOUOIdeVPNdklhdzGQTGNDGRdjpjofdWURFGdFCSdtKOKIUOISCNTdHGROGRdGRN0EJTKITgdCUHccq"
            "ORUHGOhdGKOGSdyKGTGRSd2DGRdFKGdBKRLYCNLGKTdGKOGRdx2OFKIUOIdFGSdAGRNKGTGRSgd2DGRdFKGccqORUHGOdGKO"
            "GSdyKGTGRSd2DGRdFKGdBKRLYCNLGKTdGKOGRdx2OFKIUOIdFGSdAGRNKGTGRSgd2DGRdFKGccVPRTYGTXUOIdFGSdyKGTVG"
            "RJ0MTOKYYGSgdCUEJdWGOOdLGKOGdx2OFKIUOIdVPRMKGITgdDKSdXURdsCUGRdGKOGSccuPRTYGTXUOIdFGSdyKGTVGRJ0M"
            "TOKYYGSgdCUEJdWGOOdLGKOGdx2OFKIUOIdVPRMKGITgdDKSdXURdsCUGRdGKOGSccwCJRGSdYPWKGd2DGRdGKOGdtRJ1JUO"
            "IdFGSdyKGTXKOYGSdeKNduCMMGdFGRduPRTYGTXUOIfdXUDDGSTKNNGOgccwCJRGSdYPWKGd2DGRdGKOGdtRJ1JUOIdFGSdy"
            "KGTXKOYGSdeKNduCMMGdFGRduPRTYGTXUOIfdXUdDGSTKNNGOgccCUHdqORUHGOdGKOGSdAGRNKGTGRSdGKOGOdNKTdGKOGN"
            "dOGUGOdyKGTGRdCDIGYEJMPYYGOGOdyKGTVGRTRCIgccCUHdqORUHGOdGKOGSdAGRNKGTGRSdGKOGOdNKTdGKOGNdOGUGOdy"
            "KGTGRdCDIGYEJMPYYGOGOdyKGTVGRTRCIgccbFGYYGOdtRH2MMUOIdVPOdGKOGRdtOTYEJGKFUOId2DGTdFKGdFRGKdGDGOd"
            "IGOCOOTGOdu0MMGdPFGRdVPRdGKOGNccFGYYGOdtRH2MMUOIdVPOdGKOGRdtOTYEJGKFUOId2DGRdFKGdFRGKdGDGOdIGOCO"
            "OTGOdu0MMGdPFGRdVPRdGKOGNccAGRIMGKEJdVPRdFGNdyKGTGKOKIUOISCNTdIGTRPHHGOdWKRFgdNKTdR2ELWKRLGOFGRd"
            "xRCHTdCUHXUJGDGOhccAGRIMGKEJdVPRdFGNdyKGTGKOKIUOISCNTdIGTRPHHGOdWKRFgdNKTdR2ELWKRLGOFGRdxRCHTdCU"
            "HXUJGDGOhccZ";

        rapidfuzz::Editops ops1;
        rapidfuzz::detail::levenshtein_align(ops1, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2));
        REQUIRE(s2 == ops1.apply<std::basic_string<char>>(s1, s2));
        rapidfuzz::Editops ops2;
        rapidfuzz::detail::levenshtein_align(ops2, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2), ops1.size());
        REQUIRE(ops1 == ops2);
    }
}

TEST_CASE("Levenshtein small band with score_cutoff")
{
    /* Long strings with a small score_cutoff use levenshtein_hyrroe2003_small_band. Its first loop
     * shifted by a negative amount for characters seen for the first time (only visible with
     * -fsanitize=undefined) */
    std::string s1 = "a" + std::string(98, 'x') + "b";
    std::string s2 = "c" + std::string(98, 'x') + "d";
    for (size_t i = 10; i < 90; i += 7)
        s1[i] = static_cast<char>('k' + i % 9);

    REQUIRE(levenshtein_distance(s1, s2) == 14);
    REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 14) == 14);
    REQUIRE(levenshtein_distance(s1, s2, {1, 1, 1}, 10) == 11);
    REQUIRE(rapidfuzz::levenshtein_editops(s1, s2).size() == 14);
}

TEST_CASE("Levenshtein large band (python-Levenshtein issue 9)")
{
    using namespace pythonLevenshteinIssue9;

    REQUIRE(example1.size() == 5227);
    REQUIRE(example2.size() == 5569);

    {
        std::vector<uint8_t> s1 = get_subsequence(example1, 3718, 1509);
        std::vector<uint8_t> s2 = get_subsequence(example2, 2784, 2785);

        REQUIRE(rapidfuzz::levenshtein_distance(s1, s2) == 1587);

        rapidfuzz::Editops ops1 = rapidfuzz::levenshtein_editops(s1, s2);
        REQUIRE(ops1.size() == 1587);
        REQUIRE(s2 == ops1.apply<std::vector<uint8_t>>(s1, s2));
    }

    {
        REQUIRE(rapidfuzz::levenshtein_distance(example1, example2) == 2590);
        rapidfuzz::Editops ops1 = rapidfuzz::levenshtein_editops(example1, example2);
        REQUIRE(ops1.size() == 2590);
        REQUIRE(example2 == ops1.apply<std::vector<uint8_t>>(example1, example2));
    }
}

TEST_CASE("Levenshtein large band (ocr example)")
{
    REQUIRE(ocr_example1.size() == 106514);
    REQUIRE(ocr_example2.size() == 107244);

    {
        std::vector<uint8_t> s1 = get_subsequence(ocr_example1, 51, 6541);
        std::vector<uint8_t> s2 = get_subsequence(ocr_example2, 51, 6516);

        rapidfuzz::Editops ops1;
        rapidfuzz::detail::levenshtein_align(ops1, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2));
        REQUIRE(s2 == ops1.apply<std::vector<uint8_t>>(s1, s2));
        rapidfuzz::Editops ops2;
        rapidfuzz::detail::levenshtein_align(ops2, rapidfuzz::detail::make_range(s1),
                                             rapidfuzz::detail::make_range(s2), ops1.size());
        REQUIRE(ops1 == ops2);
    }

    {
        auto dist = rapidfuzz::levenshtein_distance(ocr_example1, ocr_example2, {1, 1, 1});
        REQUIRE(dist == 5278);
    }
    {
        auto dist = rapidfuzz::levenshtein_distance(ocr_example1, ocr_example2, {1, 1, 1}, 2500);
        REQUIRE(dist == 2501);
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::levenshtein_editops(ocr_example1, ocr_example2);
        REQUIRE(ops1.size() == 5278);
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::levenshtein_editops(ocr_example1, ocr_example2, {1, 1, 1}, 5278);
        REQUIRE(ops1.size() == 5278);
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::levenshtein_editops(ocr_example1, ocr_example2, {1, 1, 1}, 2000);
        REQUIRE(ops1.size() == 5278);
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
}

#ifdef RAPIDFUZZ_SIMD
TEST_CASE("SIMD wraparound")
{
    rapidfuzz::experimental::MultiLevenshteinShort<8> scorer(4);
    scorer.insert(std::string("a"));
    scorer.insert(std::string("b"));
    scorer.insert(std::string("aa"));
    scorer.insert(std::string("bb"));
    std::vector<size_t> results(scorer.result_count());

    {
        std::string s2 = str_multiply(std::string("b"), 256);
        scorer.distance(&results[0], results.size(), s2);
        REQUIRE(results[0] == 256);
        REQUIRE(results[1] == 255);
        REQUIRE(results[2] == 256);
        REQUIRE(results[3] == 254);
    }

    {
        std::string s2 = str_multiply(std::string("b"), 300);
        scorer.distance(&results[0], results.size(), s2);
        REQUIRE(results[0] == 300);
        REQUIRE(results[1] == 299);
        REQUIRE(results[2] == 300);
        REQUIRE(results[3] == 298);
    }

    {
        std::string s2 = str_multiply(std::string("b"), 512);
        scorer.distance(&results[0], results.size(), s2);
        REQUIRE(results[0] == 512);
        REQUIRE(results[1] == 511);
        REQUIRE(results[2] == 512);
        REQUIRE(results[3] == 510);
    }
}

TEST_CASE("SIMD")
{
    SECTION("multiple sequences")
    {
        std::string s2 = "0";
        size_t count = 256 / 32 + 1;
        rapidfuzz::experimental::MultiLevenshteinShort<32> scorer(count);
        for (size_t i = 0; i < count - 1; ++i)
            scorer.insert(std::string(""));

        scorer.insert(std::string("00000000000000000"));

        std::vector<size_t> results(scorer.result_count());
        scorer.distance(&results[0], results.size(), s2);

        for (size_t i = 0; i < count - 1; ++i)
            REQUIRE(results[i] == 1);

        REQUIRE(results[count - 1] == 16);
    }
}

TEST_CASE("MultiLevenshteinShort bounds loops to result_count with oversized score buffer")
{
    constexpr size_t sentinel = 0xdeadbeefULL;

    SECTION("no-replace weights")
    {
        rapidfuzz::experimental::MultiLevenshteinShort<64> scorer(4, {1, 1, 2});
        scorer.insert(std::string("kitten"));
        scorer.insert(std::string("sitting"));
        scorer.insert(std::string("flaw"));
        scorer.insert(std::string("lawn"));

        const size_t rc = scorer.result_count();
        std::vector<size_t> results(rc + 16, sentinel);
        scorer.distance(results.data(), results.size(), std::string("kitten"));

        REQUIRE(results[0] == 0);
        REQUIRE(results[1] == 5);
        REQUIRE(results[2] == 10);
        REQUIRE(results[3] == 8);
        for (size_t i = rc; i < results.size(); ++i)
            REQUIRE(results[i] == sentinel);
    }

    SECTION("uniform scaled and zero weights")
    {
        for (size_t w : {size_t(0), size_t(2)}) {
            rapidfuzz::experimental::MultiLevenshteinShort<64> scorer(4, {w, w, w});
            scorer.insert(std::string("kitten"));
            scorer.insert(std::string("sitting"));
            scorer.insert(std::string("flaw"));
            scorer.insert(std::string("lawn"));

            const size_t rc = scorer.result_count();
            std::vector<size_t> results(rc + 16, sentinel);
            scorer.distance(results.data(), results.size(), std::string("kitten"));

            REQUIRE(results[0] == 0 * w);
            REQUIRE(results[1] == 3 * w);
            REQUIRE(results[2] == 6 * w);
            REQUIRE(results[3] == 5 * w);
            for (size_t i = rc; i < results.size(); ++i)
                REQUIRE(results[i] == sentinel);
        }
    }
}

TEST_CASE("MultiShortPatternStorage rejects strings longer than MaxLen")
{
    rapidfuzz::experimental::MultiLevenshteinShort<8> scorer(2);
    REQUIRE_THROWS_AS(scorer.insert(std::string(9, 'a')), std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.insert(std::string(256, 'a')), std::invalid_argument);

    scorer.insert(std::string("kitten"));
    scorer.insert(std::string("sitting"));
    std::vector<size_t> results(scorer.result_count(), 0);
    scorer.distance(results.data(), results.size(), std::string("kitten"));
    REQUIRE(results[0] == 0);
    REQUIRE(results[1] == 3);
}
#endif

TEST_CASE("Levenshtein cached with score_hint smaller than the length difference")
{
    /* The score_hint is used as band width, which has to be at least the length difference.
     * Otherwise the small band implementation accessed the strings out of bounds */
    for (size_t weight : {size_t(1), size_t(2)}) {
        rapidfuzz::LevenshteinWeightTable weights = {weight, weight, weight};
        for (size_t len1 : {size_t(65), size_t(100), size_t(175)}) {
            for (size_t len2 : {size_t(1), size_t(30), size_t(128), size_t(200), size_t(300)}) {
                std::string s1 = str_multiply(std::string("abcd"), len1 / 4 + 1).substr(0, len1);
                std::string s2 = str_multiply(std::string("badc"), len2 / 4 + 1).substr(0, len2);
                size_t expected = rapidfuzz::levenshtein_distance(s1, s2, weights);

                rapidfuzz::CachedLevenshtein<char> scorer(s1, weights);
                for (size_t score_hint : {size_t(0), size_t(10), size_t(31), size_t(49)})
                    REQUIRE(scorer.distance(s2, std::numeric_limits<size_t>::max(), score_hint) == expected);
            }
        }
    }
}

TEST_CASE("Levenshtein similarity with score_hint")
{
    for (size_t weight : {size_t(1), size_t(2)}) {
        rapidfuzz::LevenshteinWeightTable weights = {weight, weight, weight};
        for (size_t len2 : {size_t(1), size_t(128), size_t(298), size_t(300), size_t(500)}) {
            std::string s1 = "1" + str_multiply(std::string("abcd"), 75) + "1";
            std::string s2 = "2" + str_multiply(std::string("abcd"), len2 / 4 + 1).substr(0, len2) + "2";
            size_t maximum = weight * std::max(s1.size(), s2.size());
            size_t sim = maximum - rapidfuzz::levenshtein_distance(s1, s2, weights);

            rapidfuzz::CachedLevenshtein<char> scorer(s1, weights);
            for (size_t score_cutoff : {size_t(0), sim / 2, sim, sim + 1}) {
                size_t expected = (sim >= score_cutoff) ? sim : 0;
                for (size_t score_hint :
                     {size_t(0), sim / 2, sim, maximum, maximum + 1, std::numeric_limits<size_t>::max()})
                {
                    REQUIRE(rapidfuzz::levenshtein_similarity(s1, s2, weights, score_cutoff, score_hint) ==
                            expected);
                    REQUIRE(scorer.similarity(s2, score_cutoff, score_hint) == expected);
                }
            }
        }
    }
}

/* pointers to the same type use the diagonal transition algorithm for strings with few differences */
template <typename CharT>
static void check_levenshtein_pointers()
{
    for_each_similar_pair<CharT>([](const std::vector<CharT>& s1, const std::vector<CharT>& s2) {
        /* iterators of a deque are no pointers (and no contiguous iterators), so they always use the
         * bit-parallel algorithms */
        const std::deque<CharT> ref1(s1.begin(), s1.end());
        const std::deque<CharT> ref2(s2.begin(), s2.end());
        auto dist_ref = [&](size_t cutoff) {
            return rapidfuzz::levenshtein_distance(ref1.begin(), ref1.end(), ref2.begin(), ref2.end(),
                                                   {1, 1, 1}, cutoff);
        };
        auto dist_ptr = [&](size_t cutoff) {
            return rapidfuzz::levenshtein_distance(s1.data(), s1.data() + s1.size(), s2.data(),
                                                   s2.data() + s2.size(), {1, 1, 1}, cutoff);
        };

        size_t dist = dist_ref(SIZE_MAX);
        for (size_t cutoff : cutoffs_around(dist)) {
            size_t expected = dist <= cutoff ? dist : cutoff + 1;
            REQUIRE(dist_ref(cutoff) == expected);
            REQUIRE(dist_ptr(cutoff) == expected);
        }
    });
}

TEST_CASE("Levenshtein pointers with few differences")
{
    SECTION("uint8_t")
    {
        check_levenshtein_pointers<uint8_t>();
    }
    SECTION("uint16_t")
    {
        check_levenshtein_pointers<uint16_t>();
    }
    SECTION("uint32_t")
    {
        check_levenshtein_pointers<uint32_t>();
    }
    SECTION("char")
    {
        check_levenshtein_pointers<char>();
    }
}

TEST_CASE("Landau-Vishkin bidirectional Levenshtein distance")
{
    std::mt19937_64 gen(42);
    for (int i = 0; i < 20000; ++i) {
        size_t alphabet = 1 + gen() % 4;
        auto s1 = random_string<char>(gen() % 80, alphabet, gen);
        auto s2 = (i % 2) ? mutate_string(s1, gen() % 10, alphabet, gen)
                          : random_string<char>(gen() % 80, alphabet, gen);
        size_t dist = rapidfuzz::levenshtein_distance(s1.begin(), s1.end(), s2.begin(), s2.end());
        auto r1 = rapidfuzz::detail::make_range(s1.data(), s1.data() + s1.size());
        auto r2 = rapidfuzz::detail::make_range(s2.data(), s2.data() + s2.size());

        REQUIRE(rapidfuzz::detail::levenshtein_landau_vishkin_bidirectional(
                    r1, r2, std::max(s1.size(), s2.size())) == dist);
        size_t cutoff = gen() % 25;
        REQUIRE(rapidfuzz::detail::levenshtein_landau_vishkin_bidirectional(r1, r2, cutoff) ==
                (dist <= cutoff ? dist : cutoff + 1));
    }
}

#ifdef RAPIDFUZZ_SIMD
template <typename CharT>
static void check_multi_levenshtein_long(std::mt19937_64& gen)
{
    for (int iter = 0; iter < 150; ++iter) {
        size_t alphabet = 1 + gen() % 30;
        size_t count = 1 + gen() % 11;
        size_t base_len = gen() % 700;
        bool similar = iter % 2;
        size_t cost = (iter % 5 == 0) ? 3 : 1;

        std::vector<std::vector<CharT>> strings;
        auto base = random_string<CharT>(base_len, alphabet, gen);
        for (size_t i = 0; i < count; ++i) {
            auto s = similar ? mutate_string(base, gen() % 40, alphabet, gen)
                             : random_string<CharT>(gen() % 700, alphabet, gen);
            strings.push_back(std::move(s));
        }

        rapidfuzz::LevenshteinWeightTable weights = {cost, cost, cost};
        rapidfuzz::experimental::MultiLevenshteinLong scorer(count, weights);
        for (const auto& s : strings)
            scorer.insert(s);

        auto s2 = similar ? mutate_string(base, gen() % 40, alphabet, gen)
                          : random_string<CharT>(gen() % 700, alphabet, gen);
        std::vector<size_t> results(scorer.result_count());

        for (size_t cutoff : {std::numeric_limits<size_t>::max(), size_t(0), size_t(5), size_t(30),
                              size_t(gen() % 300), size_t(gen() % 100)})
        {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == rapidfuzz::levenshtein_distance(strings[i], s2, weights, cutoff));
        }
    }
}

TEST_CASE("MultiLevenshteinLong")
{
    std::mt19937_64 gen(42);
    SECTION("char")
    {
        check_multi_levenshtein_long<char>(gen);
    }
    SECTION("uint16_t")
    {
        check_multi_levenshtein_long<uint16_t>(gen);
    }
    SECTION("uint32_t")
    {
        check_multi_levenshtein_long<uint32_t>(gen);
    }
}
#endif
