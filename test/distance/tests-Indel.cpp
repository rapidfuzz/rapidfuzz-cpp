#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <deque>
#include <string>

#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/distance/Indel.hpp>

#include "examples/ocr.hpp"
#include "examples/pythonLevenshteinIssue9.hpp"

#include "../common.hpp"
#include "similar_strings.hpp"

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
            rapidfuzz::experimental::MultiIndelShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndelShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndelShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiIndelShort<64> simd_scorer(1);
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
            rapidfuzz::experimental::MultiIndelShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndelShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndelShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else {
            rapidfuzz::experimental::MultiIndelShort<64> simd_scorer(1);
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
            rapidfuzz::experimental::MultiIndelShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndelShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndelShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_distance(&results[0], results.size(), s2, score_cutoff);
        }
        else {
            rapidfuzz::experimental::MultiIndelShort<64> simd_scorer(1);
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
            rapidfuzz::experimental::MultiIndelShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiIndelShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiIndelShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.normalized_similarity(&results[0], results.size(), s2, score_cutoff);
        }
        else {
            rapidfuzz::experimental::MultiIndelShort<64> simd_scorer(1);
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
            REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
        }
    }
}

TEST_CASE("Indel_editops")
{
    std::string s = "Lorem ipsum.";
    std::string d = "XYZLorem ABC iPsum";

    rapidfuzz::Editops ops = rapidfuzz::indel_editops(s, d);
    REQUIRE(d == ops.apply<std::basic_string<char>>(s, d));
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
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
    }

    {
        std::string s1 = "aa";
        std::string s2 = "abb";
        rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
    }

    {
        std::string s1 = str_multiply(std::string("abb"), 8 * 64);
        std::string s2 = str_multiply(std::string("ccccca"), 8 * 64);
        rapidfuzz::Editops ops = rapidfuzz::indel_editops(s1, s2);
        REQUIRE(s2 == ops.apply<std::basic_string<char>>(s1, s2));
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
        REQUIRE(s2 == ops1.apply<std::vector<uint8_t>>(s1, s2));
    }

    {
        REQUIRE(rapidfuzz::indel_distance(example1, example2) == 2618);
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(example1, example2);
        REQUIRE(ops1.size() == 2618);
        REQUIRE(example2 == ops1.apply<std::vector<uint8_t>>(example1, example2));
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
        REQUIRE(s2 == ops1.apply<std::vector<uint8_t>>(s1, s2));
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
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(ocr_example1, ocr_example2, 8032);
        REQUIRE(ops1.size() == 8032);
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
    {
        rapidfuzz::Editops ops1 = rapidfuzz::indel_editops(ocr_example1, ocr_example2, 2000);
        REQUIRE(ops1.size() == 8032);
        REQUIRE(ocr_example2 == ops1.apply<std::vector<uint8_t>>(ocr_example1, ocr_example2));
    }
}

/* pointers to the same type use the O(ND) algorithm of Myers for strings with few differences */
template <typename CharT>
static void check_indel_pointers()
{
    for_each_similar_pair<CharT>([](const std::vector<CharT>& s1, const std::vector<CharT>& s2) {
        /* iterators of a deque are no pointers (and no contiguous iterators), so they always use the
         * bit-parallel algorithms */
        const std::deque<CharT> ref1(s1.begin(), s1.end());
        const std::deque<CharT> ref2(s2.begin(), s2.end());
        auto dist_ref = [&](size_t cutoff) {
            return rapidfuzz::indel_distance(ref1.begin(), ref1.end(), ref2.begin(), ref2.end(), cutoff);
        };
        auto dist_ptr = [&](size_t cutoff) {
            return rapidfuzz::indel_distance(s1.data(), s1.data() + s1.size(), s2.data(),
                                             s2.data() + s2.size(), cutoff);
        };
        auto sim_ref = [&](size_t cutoff) {
            return rapidfuzz::lcs_seq_similarity(ref1.begin(), ref1.end(), ref2.begin(), ref2.end(), cutoff);
        };
        auto sim_ptr = [&](size_t cutoff) {
            return rapidfuzz::lcs_seq_similarity(s1.data(), s1.data() + s1.size(), s2.data(),
                                                 s2.data() + s2.size(), cutoff);
        };

        size_t dist = dist_ref(SIZE_MAX);
        for (size_t cutoff : cutoffs_around(dist)) {
            size_t expected = dist <= cutoff ? dist : cutoff + 1;
            REQUIRE(dist_ref(cutoff) == expected);
            REQUIRE(dist_ptr(cutoff) == expected);
        }

        size_t sim = sim_ref(0);
        REQUIRE(sim == (s1.size() + s2.size() - dist) / 2);
        for (size_t cutoff : cutoffs_around(sim)) {
            size_t expected = sim >= cutoff ? sim : 0;
            REQUIRE(sim_ref(cutoff) == expected);
            REQUIRE(sim_ptr(cutoff) == expected);
        }
    });
}

TEST_CASE("Indel pointers with few differences")
{
    SECTION("uint8_t")
    {
        check_indel_pointers<uint8_t>();
    }
    SECTION("uint16_t")
    {
        check_indel_pointers<uint16_t>();
    }
    SECTION("uint32_t")
    {
        check_indel_pointers<uint32_t>();
    }
    SECTION("char")
    {
        check_indel_pointers<char>();
    }
}

TEST_CASE("Myers bidirectional Indel distance")
{
    std::mt19937_64 gen(42);
    for (int i = 0; i < 20000; ++i) {
        size_t alphabet = 1 + gen() % 4;
        auto s1 = random_string<char>(gen() % 80, alphabet, gen);
        auto s2 = (i % 2) ? mutate_string(s1, gen() % 10, alphabet, gen)
                          : random_string<char>(gen() % 80, alphabet, gen);
        size_t dist = rapidfuzz::indel_distance(s1.begin(), s1.end(), s2.begin(), s2.end());
        auto r1 = rapidfuzz::detail::make_range(s1.data(), s1.data() + s1.size());
        auto r2 = rapidfuzz::detail::make_range(s2.data(), s2.data() + s2.size());

        REQUIRE(rapidfuzz::detail::lcs_seq_myers_bidirectional(r1, r2, s1.size() + s2.size()) == dist);
        size_t cutoff = gen() % 25;
        REQUIRE(rapidfuzz::detail::lcs_seq_myers_bidirectional(r1, r2, cutoff) ==
                (dist <= cutoff ? dist : cutoff + 1));
    }
}

#ifdef RAPIDFUZZ_SIMD
template <typename CharT>
static void check_multi_indel_long(std::mt19937_64& gen)
{
    /* every word stores 63 characters, so these are the lengths around the block boundaries */
    static const size_t lens[] = {0, 1, 2, 62, 63, 64, 65, 125, 126, 127, 189, 200, 300, 500};
    static const size_t lens_count = sizeof(lens) / sizeof(lens[0]);

    for (int iter = 0; iter < 200; ++iter) {
        size_t alphabet = 1 + gen() % 6;
        size_t count = 1 + gen() % 11;
        size_t base_len = lens[gen() % lens_count] + gen() % 3;
        bool similar = iter % 3 != 0;

        std::vector<std::vector<CharT>> strings;
        auto base = random_string<CharT>(base_len, alphabet, gen);
        for (size_t i = 0; i < count; ++i)
            strings.push_back(similar ? mutate_string(base, gen() % 40, alphabet, gen)
                                      : random_string<CharT>(lens[gen() % lens_count], alphabet, gen));

        rapidfuzz::experimental::MultiIndelLong scorer(count);
        for (const auto& str : strings)
            scorer.insert(str);

        auto s2 = similar ? mutate_string(base, gen() % 40, alphabet, gen)
                          : random_string<CharT>(lens[gen() % lens_count], alphabet, gen);
        std::vector<size_t> results(scorer.result_count());

        for (size_t cutoff : {std::numeric_limits<size_t>::max(), size_t(0), size_t(5), size_t(30),
                              size_t(gen() % 100), size_t(gen() % 1000)})
        {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == rapidfuzz::indel_distance(strings[i], s2, cutoff));
        }

        std::vector<double> norm_results(scorer.result_count());
        for (double cutoff : {0.0, 0.5, 0.9, 1.0}) {
            scorer.normalized_similarity(&norm_results[0], norm_results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(norm_results[i] == rapidfuzz::indel_normalized_similarity(strings[i], s2, cutoff));
        }

        /* the cutoff that is just reached has the smallest band */
        for (size_t i = 0; i < count; ++i) {
            size_t dist = rapidfuzz::indel_distance(strings[i], s2);
            scorer.distance(&results[0], results.size(), s2, dist);
            REQUIRE(results[i] == dist);
            if (dist == 0) continue;
            scorer.distance(&results[0], results.size(), s2, dist - 1);
            REQUIRE(results[i] == dist);
        }
    }
}

TEST_CASE("MultiIndelLong")
{
    std::mt19937_64 gen(42);
    SECTION("char")
    {
        check_multi_indel_long<char>(gen);
    }
    SECTION("uint16_t")
    {
        check_multi_indel_long<uint16_t>(gen);
    }
    SECTION("uint32_t")
    {
        check_multi_indel_long<uint32_t>(gen);
    }
}

template <typename Scorer, int MaxCutoff, typename CharT, typename Reference>
static void check_multi_indel_small_band(std::mt19937_64& gen, Reference distance)
{
    /* lengths around the lane sizes and strings, which are not longer than MaxCutoff */
    static const size_t lens[] = {0, 1, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 200, 300};
    static const size_t lens_count = sizeof(lens) / sizeof(lens[0]);

    for (int iter = 0; iter < 200; ++iter) {
        size_t alphabet = 1 + gen() % 6;
        size_t count = 1 + gen() % 40;
        auto base = random_string<CharT>(lens[gen() % lens_count], alphabet, gen);

        std::vector<std::vector<CharT>> strings;
        size_t longest = 0;
        for (size_t i = 0; i < count; ++i) {
            strings.push_back((i % 4) ? mutate_string(base, gen() % (MaxCutoff + 2), alphabet, gen)
                                      : random_string<CharT>(lens[gen() % lens_count], alphabet, gen));
            longest = std::max(longest, strings.back().size());
        }

        Scorer scorer(count, longest);
        for (const auto& str : strings)
            scorer.insert(str);

        auto s2 = mutate_string(base, gen() % 3, alphabet, gen);
        std::vector<size_t> results(scorer.result_count());
        for (size_t cutoff = 0; cutoff <= static_cast<size_t>(MaxCutoff); ++cutoff) {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == distance(strings[i], s2, cutoff));
        }
    }
}

template <typename CharT>
static void check_multi_indel_small_band_all()
{
    namespace multi = rapidfuzz::experimental;
    std::mt19937_64 gen(42);
    auto distance = [](const std::vector<CharT>& s1, const std::vector<CharT>& s2, size_t cutoff) {
        return rapidfuzz::indel_distance(s1, s2, cutoff);
    };
    check_multi_indel_small_band<multi::MultiIndelSmallBand<3>, 3, CharT>(gen, distance);
    check_multi_indel_small_band<multi::MultiIndelSmallBand<7>, 7, CharT>(gen, distance);
    check_multi_indel_small_band<multi::MultiIndelSmallBand<15>, 15, CharT>(gen, distance);
}

TEST_CASE("MultiIndelSmallBand")
{
    SECTION("char")
    {
        check_multi_indel_small_band_all<char>();
    }
    SECTION("uint16_t")
    {
        check_multi_indel_small_band_all<uint16_t>();
    }
    SECTION("uint32_t")
    {
        check_multi_indel_small_band_all<uint32_t>();
    }
}

TEST_CASE("MultiIndelSmallBand with lengths that only differ by a multiple of the lane size")
{
    /* the lengths are equal modulo 2^8 / 2^16 */
    std::string s2(20, 'a');
    std::vector<size_t> results;

    rapidfuzz::experimental::MultiIndelSmallBand<3> scorer8(3, 532);
    scorer8.insert(std::string(20 + 256, 'a'));
    scorer8.insert(std::string(18, 'a'));
    scorer8.insert(std::string(20 + 512, 'a'));
    results.resize(scorer8.result_count());
    scorer8.distance(results.data(), results.size(), s2, 3);
    REQUIRE(results[0] == 4);
    REQUIRE(results[1] == 2);
    REQUIRE(results[2] == 4);

    rapidfuzz::experimental::MultiIndelSmallBand<7> scorer16(2, 20 + 65536);
    scorer16.insert(std::string(20 + 65536, 'a'));
    scorer16.insert(std::string(25, 'a'));
    results.resize(scorer16.result_count());
    scorer16.distance(results.data(), results.size(), s2, 7);
    REQUIRE(results[0] == 8);
    REQUIRE(results[1] == 5);
    scorer16.distance(results.data(), results.size(), std::string(20 + 65536, 'a'), 7);
    REQUIRE(results[0] == 0);
    REQUIRE(results[1] == 8);
}

TEST_CASE("MultiIndelSmallBand with more differences than a lane is able to count")
{
    /* the strings have exactly 2^8 / 2^16 characters without a match */
    std::vector<size_t> results;

    rapidfuzz::experimental::MultiIndelSmallBand<3> scorer8(2, 300);
    scorer8.insert(std::string(300, 'a'));
    scorer8.insert(std::string(256, 'b') + std::string(43, 'a'));
    results.resize(scorer8.result_count());
    scorer8.distance(results.data(), results.size(), std::string(256, 'b') + std::string(44, 'a'), 3);
    REQUIRE(results[0] == 4);
    REQUIRE(results[1] == 1);

    rapidfuzz::experimental::MultiIndelSmallBand<7> scorer16(2, 65600);
    scorer16.insert(std::string(65600, 'a'));
    scorer16.insert(std::string(65536, 'b') + std::string(63, 'a'));
    results.resize(scorer16.result_count());
    scorer16.distance(results.data(), results.size(), std::string(65536, 'b') + std::string(64, 'a'), 7);
    REQUIRE(results[0] == 8);
    REQUIRE(results[1] == 1);
}

TEST_CASE("MultiIndelSmallBand uses the distance for every kind of score_cutoff")
{
    std::vector<std::string> strings = {"abcdefghijkl", "abcdefghijk", "abcdXfghijkl", "xyz"};
    std::string s2 = "abcdefghijkl";
    rapidfuzz::experimental::MultiIndelSmallBand<3> scorer(strings.size(), 12);
    for (const auto& str : strings)
        scorer.insert(str);

    std::vector<size_t> results(scorer.result_count());
    scorer.similarity(results.data(), results.size(), s2, 21);
    for (size_t i = 0; i < strings.size(); ++i)
        REQUIRE(results[i] == rapidfuzz::indel_similarity(strings[i], s2, 21));

    std::vector<double> norm_results(scorer.result_count());
    scorer.normalized_similarity(norm_results.data(), norm_results.size(), s2, 0.9);
    for (size_t i = 0; i < strings.size(); ++i)
        REQUIRE(norm_results[i] == rapidfuzz::indel_normalized_similarity(strings[i], s2, 0.9));
    scorer.normalized_distance(norm_results.data(), norm_results.size(), s2, 0.05);
    for (size_t i = 0; i < strings.size(); ++i)
        REQUIRE(norm_results[i] == rapidfuzz::indel_normalized_distance(strings[i], s2, 0.05));
}

TEST_CASE("MultiIndelSmallBand rejects invalid arguments")
{
    rapidfuzz::experimental::MultiIndelSmallBand<3> scorer(2, 5);
    std::vector<size_t> results(scorer.result_count());
    scorer.insert(std::string("abcde"));
    REQUIRE_THROWS_AS(scorer.distance(results.data(), results.size(), std::string("abcde"), 1),
                      std::logic_error);
    REQUIRE_THROWS_AS(scorer.insert(std::string("abcdef")), std::invalid_argument);
    scorer.insert(std::string("abc"));
    REQUIRE_THROWS_AS(scorer.insert(std::string("abc")), std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.distance(results.data(), results.size(), std::string("abcde"), 4),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.distance(results.data(), results.size(), std::string("abcde")),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.distance(results.data(), results.size() - 1, std::string("abcde"), 1),
                      std::invalid_argument);
}
#endif
