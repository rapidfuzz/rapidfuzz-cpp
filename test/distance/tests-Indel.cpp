#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <string>

#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/distance/Indel.hpp>

#include "examples/ocr.hpp"
#include "examples/pythonLevenshteinIssue9.hpp"

#include "../common.hpp"

using Catch::Matchers::WithinAbs;

template <typename Sentence1, typename Sentence2>
size_t indel_distance(const Sentence1& s1, const Sentence2& s2,
                      size_t max = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::indel_distance(s1, s2, max);
    size_t res2 = rapidfuzz::indel_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::indel_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                            make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedIndel<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.distance(s2, max);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiIndel<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndel<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndel<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiIndel<64> simd_scorer(1);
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
size_t indel_similarity(const Sentence1& s1, const Sentence2& s2, size_t max = 0)
{
    size_t res1 = rapidfuzz::indel_similarity(s1, s2, max);
    size_t res2 = rapidfuzz::indel_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::indel_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                              make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedIndel<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.similarity(s2, max);
    size_t res5 = scorer.similarity(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiIndel<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndel<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndel<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else {
            rapidfuzz::experimental::MultiIndel<64> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }

        REQUIRE(res1 == results[0]);
    }
#endif
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    return res1;
}

template <typename Sentence1, typename Sentence2>
double indel_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    double res1 = rapidfuzz::indel_normalized_distance(s1, s2, score_cutoff);
    double res2 =
        rapidfuzz::indel_normalized_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), score_cutoff);
    double res3 =
        rapidfuzz::indel_normalized_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                             make_bidir(s2.begin()), make_bidir(s2.end()), score_cutoff);
    rapidfuzz::CachedIndel<rapidfuzz::char_type<Sentence1>> scorer(s1);
    double res4 = scorer.normalized_distance(s2, score_cutoff);
    double res5 = scorer.normalized_distance(s2.begin(), s2.end(), score_cutoff);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<double> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiIndel<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndel<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndel<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else {
            rapidfuzz::experimental::MultiIndel<64> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }

        REQUIRE_THAT(res1, WithinAbs(results[0], 0.0001));
    }
#endif
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

template <typename Sentence1, typename Sentence2>
double indel_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    double res1 = rapidfuzz::indel_normalized_similarity(s1, s2, score_cutoff);
    double res2 =
        rapidfuzz::indel_normalized_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), score_cutoff);
    double res3 =
        rapidfuzz::indel_normalized_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                               make_bidir(s2.begin()), make_bidir(s2.end()), score_cutoff);
    rapidfuzz::CachedIndel<rapidfuzz::char_type<Sentence1>> scorer(s1);
    double res4 = scorer.normalized_similarity(s2, score_cutoff);
    double res5 = scorer.normalized_similarity(s2.begin(), s2.end(), score_cutoff);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<double> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiIndel<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndel<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndel<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else {
            rapidfuzz::experimental::MultiIndel<64> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }

        REQUIRE_THAT(res1, WithinAbs(results[0], 0.0001));
    }
#endif
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

TEST_CASE("Indel")
{
    std::string test = "aaaa";
    std::string replace_all = "bbbb";

    SECTION("similar strings")
    {
        REQUIRE(indel_distance(test, test) == 0);
        REQUIRE(indel_similarity(test, test) == 8);
        REQUIRE(indel_normalized_distance(test, test) == 0.0);
        REQUIRE(indel_normalized_similarity(test, test) == 1.0);
    }

    SECTION("completly different strings")
    {
        REQUIRE(indel_distance(test, replace_all) == 8);
        REQUIRE(indel_similarity(test, replace_all) == 0);
        REQUIRE(indel_normalized_distance(test, replace_all) == 1.0);
        REQUIRE(indel_normalized_similarity(test, replace_all) == 0.0);
    }

    SECTION("some tests for mbleven")
    {
        std::string a = "South Korea";
        std::string b = "North Korea";
        REQUIRE(indel_distance(a, b) == 4);
        REQUIRE(indel_distance(a, b, 5) == 4);
        REQUIRE(indel_distance(a, b, 4) == 4);
        REQUIRE(indel_distance(a, b, 3) == 4);
        REQUIRE(indel_distance(a, b, 2) == 3);
        REQUIRE(indel_distance(a, b, 1) == 2);
        REQUIRE(indel_distance(a, b, 0) == 1);

        a = "aabc";
        b = "cccd";
        REQUIRE(indel_distance(a, b) == 6);
        REQUIRE(indel_distance(a, b, 6) == 6);
        REQUIRE(indel_distance(a, b, 5) == 6);
        REQUIRE(indel_distance(a, b, 4) == 5);
        REQUIRE(indel_distance(a, b, 3) == 4);
        REQUIRE(indel_distance(a, b, 2) == 3);
        REQUIRE(indel_distance(a, b, 1) == 2);
        REQUIRE(indel_distance(a, b, 0) == 1);
    }

    SECTION("testCachedImplementation")
    {
        std::string a = "001";
        std::string b = "220";
        REQUIRE_THAT(rapidfuzz::indel_normalized_similarity(a, b), WithinAbs(0.3333333, 0.000001));
        REQUIRE_THAT(rapidfuzz::CachedIndel<char>(a).normalized_similarity(b),
                     WithinAbs(0.3333333, 0.000001));
    }

    SECTION("test banded implementation")
    {
        {
            std::string s1 = "ddccbccc";
            std::string s2 = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                             "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaccacccaccaaaaaaaa"
                             "daaaaaaaaccccaccccccaaaaaaaccccaaacccaccccadddaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                             "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaccccccccacccaaaaaacccaaaaaacccacccaaaaaacccdccc"
                             "cccacccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccddddddaaaaaaaa"
                             "aaaaaaaaaaaaaaaaaacacccaaaaaacccddddaaaaaaaaaaaaaaaaaaaaaaaaaaaaaccccaaaaaaaaaa"
                             "ccccccaadddaaaaaaaaaaaaaaaaaaaaaacaaaaaa";
            REQUIRE(indel_distance(s1, s2) == 508);
            REQUIRE(indel_distance(s1, s2, 508) == 508);
            REQUIRE(indel_distance(s1, s2, 507) == 508);
            REQUIRE(indel_distance(s1, s2, std::numeric_limits<size_t>::max()) == 508);
        }

        {
            std::string s1 = "bbbdbbmbbbbbbbbbBbfbbbbbbbbbbbbbbbbbbbrbbbbbrbbbbbdbnbbbjbhbbbbbbbbbhbbbbbCbobb"
                             "bxbbbbbkbbbAbxbbwbbbtbcbbbbebbiblbbbbqbbbbbbpbbbbbbubbbkbbDbbbhbkbCbbgbbrbbbbbb"
                             "bbbbbkbyvbbsbAbbbbz";
            std::string s2 = "jaaagaaqyaaaanrCfwaaxaeahtaaaCzaaaspaaBkvaaaaqDaacndaaeolwiaaauaaaaaaamA";

            REQUIRE(indel_distance(s1, s2) == 231);

            rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
            REQUIRE(s2 == rapidfuzz::editops_apply_str<char>(ops, s1, s2));
        }
    }
}

TEST_CASE("Indel_editops")
{
    std::string s = "Lorem ipsum.";
    std::string d = "XYZLorem ABC iPsum";

    rapidfuzz::Editops ops = rapidfuzz::indel_editops(s, d);
    REQUIRE(d == rapidfuzz::editops_apply_str<char>(ops, s, d));
    REQUIRE(ops.get_src_len() == s.size());
    REQUIRE(ops.get_dest_len() == d.size());
}

TEST_CASE("Indel_find_hirschberg_pos")
{
    {
        std::string s1 = str_multiply(std::string("abb"), 2);
        std::string s2 = str_multiply(std::string("ccccca"), 2);

        auto hpos = rapidfuzz::detail::find_lcs_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                               rapidfuzz::detail::make_range(s2), 14);
        REQUIRE(hpos.left_sim == 1);
        REQUIRE(hpos.right_sim == 1);
        REQUIRE(hpos.s2_mid == 6);
        REQUIRE(hpos.s1_mid == 1);
    }

    {
        std::string s1 = str_multiply(std::string("abb"), 8 * 64);
        std::string s2 = str_multiply(std::string("ccccca"), 8 * 64);

        auto hpos = rapidfuzz::detail::find_lcs_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                               rapidfuzz::detail::make_range(s2), 3584);
        REQUIRE(hpos.left_sim == 256);
        REQUIRE(hpos.right_sim == 256);
        REQUIRE(hpos.s2_mid == 1536);
        REQUIRE(hpos.s1_mid == 766);
    }

    {
        std::string s1 = "aaaa";
        std::string s2 = "bbbbbbaaaa";

        auto hpos = rapidfuzz::detail::find_lcs_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                               rapidfuzz::detail::make_range(s2), 6);
        REQUIRE(hpos.left_sim == 0);
        REQUIRE(hpos.right_sim == 4);
        REQUIRE(hpos.s2_mid == 5);
        REQUIRE(hpos.s1_mid == 0);
    }
}

TEST_CASE("Indel_editops[fuzzing_regressions]")
{
    /* Test regressions of bugs found through fuzzing */
    {
        std::string s1 = "b";
        std::string s2 = "aaaaaaaaaaaaaaaabbaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(s2 == rapidfuzz::editops_apply_str<char>(ops, s1, s2));
    }

    {
        std::string s1 = "aa";
        std::string s2 = "abb";
        rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(s2 == rapidfuzz::editops_apply_str<char>(ops, s1, s2));
    }

    {
        std::string s1 = str_multiply(std::string("abb"), 8 * 64);
        std::string s2 = str_multiply(std::string("ccccca"), 8 * 64);
        rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(s2 == rapidfuzz::editops_apply_str<char>(ops, s1, s2));
    }
}

TEST_CASE("Indel large band (python-Levenshtein issue 9)")
{
    using namespace pythonLevenshteinIssue9;

    REQUIRE(example1.size() == 5227);
    REQUIRE(example2.size() == 5569);

    {
        std::vector<uint8_t> s1 = get_subsequence(example1, 3718, 1509);
        std::vector<uint8_t> s2 = get_subsequence(example2, 2784, 2785);

        REQUIRE(rapidfuzz::indel_distance(s1, s2) == 1608);

        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(ops1.size() == 1608);
        REQUIRE(s2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, s1, s2));
    }

    {
        REQUIRE(rapidfuzz::indel_distance(example1, example2) == 2618);
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(example1, example2);
        REQUIRE(ops1.size() == 2618);
        REQUIRE(example2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, example1, example2));
    }
}

TEST_CASE("Indel large band (ocr example)")
{
    REQUIRE(ocr_example1.size() == 106514);
    REQUIRE(ocr_example2.size() == 107244);

    {
        std::vector<uint8_t> s1 = get_subsequence(ocr_example1, 51, 6541);
        std::vector<uint8_t> s2 = get_subsequence(ocr_example2, 51, 6516);

        REQUIRE(rapidfuzz::indel_distance(s1, s2) == 223);

        rapidfuzz::Editops ops1;
        rapidfuzz::detail::lcs_align_hirschberg(ops1, rapidfuzz::detail::make_range(s1),
                                                rapidfuzz::detail::make_range(s2));
        REQUIRE(s2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, s1, s2));
        rapidfuzz::Editops ops2;
        rapidfuzz::detail::lcs_align_hirschberg(ops2, rapidfuzz::detail::make_range(s1),
                                                rapidfuzz::detail::make_range(s2), 0, 0, 0, ops1.size());
        REQUIRE(ops1 == ops2);
    }

    {
        auto dist = rapidfuzz::indel_distance(ocr_example1, ocr_example2);
        REQUIRE(dist == 8032);
    }
    {
        auto dist = rapidfuzz::indel_distance(ocr_example1, ocr_example2, 2500);
        REQUIRE(dist == 2501);
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(ocr_example1, ocr_example2);
        REQUIRE(ops1.size() == 8032);
        REQUIRE(ocr_example2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(ocr_example1, ocr_example2, 8032);
        REQUIRE(ops1.size() == 8032);
        REQUIRE(ocr_example2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(ocr_example1, ocr_example2, 2000);
        REQUIRE(ops1.size() == 8032);
        REQUIRE(ocr_example2 == rapidfuzz::editops_apply_vec<uint8_t>(ops1, ocr_example1, ocr_example2));
    }
}
