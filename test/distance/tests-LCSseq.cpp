#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <algorithm>
#include <random>
#include <rapidfuzz/distance/LCSseq.hpp>
#include <string>

#include <rapidfuzz/distance/Indel.hpp>

#include "../common.hpp"
#include "similar_strings.hpp"

using Catch::Matchers::WithinAbs;

template <typename Sentence1, typename Sentence2>
size_t lcs_seq_distance(const Sentence1& s1, const Sentence2& s2,
                        size_t max = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::lcs_seq_distance(s1, s2, max);
    size_t res2 = rapidfuzz::lcs_seq_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::lcs_seq_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                              make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedLCSseq<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.distance(s2, max);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiLCSseqShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiLCSseqShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiLCSseqShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiLCSseqShort<64> simd_scorer(1);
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
size_t lcs_seq_similarity(const Sentence1& s1, const Sentence2& s2, size_t max = 0)
{
    size_t res1 = rapidfuzz::lcs_seq_similarity(s1, s2, max);
    size_t res2 = rapidfuzz::lcs_seq_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::lcs_seq_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedLCSseq<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.similarity(s2, max);
    size_t res5 = scorer.similarity(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiLCSseqShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiLCSseqShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiLCSseqShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.similarity(&results[0], results.size(), s2, max);
        }
        else {
            rapidfuzz::experimental::MultiLCSseqShort<64> simd_scorer(1);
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
double lcs_seq_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    double res1 = rapidfuzz::lcs_seq_normalized_distance(s1, s2, score_cutoff);
    double res2 =
        rapidfuzz::lcs_seq_normalized_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), score_cutoff);
    double res3 =
        rapidfuzz::lcs_seq_normalized_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                               make_bidir(s2.begin()), make_bidir(s2.end()), score_cutoff);
    rapidfuzz::CachedLCSseq<rapidfuzz::char_type<Sentence1>> scorer(s1);
    double res4 = scorer.normalized_distance(s2, score_cutoff);
    double res5 = scorer.normalized_distance(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

template <typename Sentence1, typename Sentence2>
double lcs_seq_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    double res1 = rapidfuzz::lcs_seq_normalized_similarity(s1, s2, score_cutoff);
    double res2 =
        rapidfuzz::lcs_seq_normalized_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), score_cutoff);
    double res3 =
        rapidfuzz::lcs_seq_normalized_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                 make_bidir(s2.begin()), make_bidir(s2.end()), score_cutoff);
    rapidfuzz::CachedLCSseq<rapidfuzz::char_type<Sentence1>> scorer(s1);
    double res4 = scorer.normalized_similarity(s2, score_cutoff);
    double res5 = scorer.normalized_similarity(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

TEST_CASE("LCSseq")
{
    std::string test = "aaaa";
    std::string replace_all = "bbbb";

    SECTION("similar strings")
    {
        REQUIRE(lcs_seq_distance(test, test) == 0);
        REQUIRE(lcs_seq_similarity(test, test) == 4);
        REQUIRE(lcs_seq_normalized_distance(test, test) == 0.0);
        REQUIRE(lcs_seq_normalized_similarity(test, test) == 1.0);
    }

    SECTION("completly different strings")
    {
        REQUIRE(rapidfuzz::lcs_seq_distance(test, replace_all) == 4);
        REQUIRE(rapidfuzz::lcs_seq_similarity(test, replace_all) == 0);
        REQUIRE(rapidfuzz::lcs_seq_normalized_distance(test, replace_all) == 1.0);
        REQUIRE(rapidfuzz::lcs_seq_normalized_similarity(test, replace_all) == 0.0);
    }

    SECTION("some tests for mbleven")
    {
        std::string a = "South Korea";
        std::string b = "North Korea";
        REQUIRE(lcs_seq_similarity(a, b) == 9);
        REQUIRE(lcs_seq_similarity(a, b, 9) == 9);
        REQUIRE(lcs_seq_similarity(a, b, 10) == 0);

        REQUIRE(lcs_seq_distance(a, b) == 2);
        REQUIRE(lcs_seq_distance(a, b, 4) == 2);
        REQUIRE(lcs_seq_distance(a, b, 3) == 2);
        REQUIRE(lcs_seq_distance(a, b, 2) == 2);
        REQUIRE(lcs_seq_distance(a, b, 1) == 2);
        REQUIRE(lcs_seq_distance(a, b, 0) == 1);

        a = "aabc";
        b = "cccd";
        REQUIRE(lcs_seq_similarity(a, b) == 1);
        REQUIRE(lcs_seq_similarity(a, b, 1) == 1);
        REQUIRE(lcs_seq_similarity(a, b, 2) == 0);

        REQUIRE(lcs_seq_distance(a, b) == 3);
        REQUIRE(lcs_seq_distance(a, b, 4) == 3);
        REQUIRE(lcs_seq_distance(a, b, 3) == 3);
        REQUIRE(lcs_seq_distance(a, b, 2) == 3);
        REQUIRE(lcs_seq_distance(a, b, 1) == 2);
        REQUIRE(lcs_seq_distance(a, b, 0) == 1);
    }

    SECTION("testCachedImplementation")
    {
        std::string a = "001";
        std::string b = "220";
        REQUIRE(1 == rapidfuzz::lcs_seq_similarity(a, b));
        REQUIRE(1 == rapidfuzz::CachedLCSseq<char>(a).similarity(b));
    }
}

#ifdef RAPIDFUZZ_SIMD
TEST_CASE("SIMD wraparound")
{
    rapidfuzz::experimental::MultiLCSseqShort<8> scorer(4);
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

template <typename CharT>
static void check_multi_lcs_seq_long(std::mt19937_64& gen)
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

        rapidfuzz::experimental::MultiLCSseqLong scorer(count);
        for (const auto& str : strings)
            scorer.insert(str);

        auto s2 = similar ? mutate_string(base, gen() % 40, alphabet, gen)
                          : random_string<CharT>(lens[gen() % lens_count], alphabet, gen);
        std::vector<size_t> results(scorer.result_count());

        for (size_t cutoff : {size_t(0), size_t(1), size_t(gen() % 100), size_t(gen() % 500), base_len / 2,
                              base_len, std::numeric_limits<size_t>::max()})
        {
            scorer.similarity(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == rapidfuzz::lcs_seq_similarity(strings[i], s2, cutoff));
        }

        for (size_t cutoff : {size_t(0), size_t(5), size_t(gen() % 300), std::numeric_limits<size_t>::max()})
        {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == rapidfuzz::lcs_seq_distance(strings[i], s2, cutoff));
        }

        /* the cutoff that is just reached has the smallest band */
        for (size_t i = 0; i < count; ++i) {
            size_t sim = rapidfuzz::lcs_seq_similarity(strings[i], s2);
            scorer.similarity(&results[0], results.size(), s2, sim);
            REQUIRE(results[i] == sim);
            scorer.similarity(&results[0], results.size(), s2, sim + 1);
            REQUIRE(results[i] == 0);
        }
    }
}

TEST_CASE("MultiLCSseqLong")
{
    std::mt19937_64 gen(42);
    SECTION("char")
    {
        check_multi_lcs_seq_long<char>(gen);
    }
    SECTION("uint16_t")
    {
        check_multi_lcs_seq_long<uint16_t>(gen);
    }
    SECTION("uint32_t")
    {
        check_multi_lcs_seq_long<uint32_t>(gen);
    }
}

TEST_CASE("MultiLCSseqLong with many different wide characters")
{
    /* characters above 255 are stored in a hashmap instead of an array */
    std::mt19937_64 gen(42);
    static const size_t lens[] = {62, 63, 64, 126, 127, 400, 1000};
    for (size_t len : lens) {
        std::vector<std::vector<uint32_t>> strings;
        rapidfuzz::experimental::MultiLCSseqLong scorer(5);
        auto random_wide = [&](size_t length) {
            std::vector<uint32_t> str(length);
            for (auto& ch : str)
                ch = static_cast<uint32_t>(200 + 977 * (gen() % 300));
            return str;
        };

        auto s2 = random_wide(len);
        for (size_t i = 0; i < 5; ++i) {
            auto str = (i % 2) ? s2 : random_wide(len + i);
            if (i % 2) std::rotate(str.begin(), str.begin() + static_cast<ptrdiff_t>(i * 7), str.end());
            strings.push_back(str);
            scorer.insert(str);
        }

        std::vector<size_t> results(scorer.result_count());
        for (size_t cutoff : {size_t(0), len / 2, len - 7, len - 6}) {
            scorer.similarity(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < 5; ++i)
                REQUIRE(results[i] == rapidfuzz::lcs_seq_similarity(strings[i], s2, cutoff));
        }
    }
}

TEST_CASE("MultiLCSseqLong with a small band")
{
    /* score cutoffs with at most 63 diagonals inside the band use a single word per string */
    std::mt19937_64 gen(42);
    auto random_wide = [&](size_t length) {
        std::vector<uint32_t> str(length);
        for (auto& ch : str)
            ch = static_cast<uint32_t>(200 + 977 * (gen() % 300));
        return str;
    };

    static const size_t lens[] = {64, 65, 126, 127, 130, 189, 190, 400};
    static const size_t shifts[] = {0, 1, 2, 30, 31, 32, 61, 62, 63, 64};
    static const size_t offsets[] = {0, 1, 4};
    for (size_t len : lens) {
        for (size_t shift : shifts) {
            auto s2 = random_wide(len);

            /* the path has to follow the border of the band on the left / right side or leave it */
            std::vector<std::vector<uint32_t>> strings(5, s2);
            auto prefix = random_wide(shift);
            strings[0].insert(strings[0].begin(), prefix.begin(), prefix.end());
            strings[1].erase(strings[1].begin(),
                             strings[1].begin() + static_cast<ptrdiff_t>(std::min(shift, len)));
            strings[2].insert(strings[2].end(), prefix.begin(), prefix.end());
            strings[3].resize(len - std::min(shift, len));
            for (size_t i = 0; i < shift / 2; ++i)
                strings[4][gen() % len] = 199;

            for (size_t offset : offsets) {
                std::rotate(strings.begin(), strings.begin() + static_cast<ptrdiff_t>(offset), strings.end());
                rapidfuzz::experimental::MultiLCSseqLong scorer(strings.size());
                for (const auto& str : strings)
                    scorer.insert(str);

                std::vector<size_t> results(scorer.result_count());
                for (const auto& str : strings) {
                    size_t sim = rapidfuzz::lcs_seq_similarity(str, s2);
                    for (size_t cutoff : {sim - std::min<size_t>(sim, 1), sim, sim + 1}) {
                        scorer.similarity(&results[0], results.size(), s2, cutoff);
                        for (size_t i = 0; i < strings.size(); ++i)
                            REQUIRE(results[i] == rapidfuzz::lcs_seq_similarity(strings[i], s2, cutoff));
                    }
                }
            }
        }
    }
}

template <typename Scorer, int MaxCutoff, typename CharT, typename Reference>
static void check_multi_lcs_seq_small_band(std::mt19937_64& gen, Reference distance)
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
static void check_multi_lcs_seq_small_band_all()
{
    namespace multi = rapidfuzz::experimental;
    std::mt19937_64 gen(42);
    auto distance = [](const std::vector<CharT>& s1, const std::vector<CharT>& s2, size_t cutoff) {
        return rapidfuzz::lcs_seq_distance(s1, s2, cutoff);
    };
    check_multi_lcs_seq_small_band<multi::MultiLCSseqSmallBand<3>, 3, CharT>(gen, distance);
    check_multi_lcs_seq_small_band<multi::MultiLCSseqSmallBand<7>, 7, CharT>(gen, distance);
    check_multi_lcs_seq_small_band<multi::MultiLCSseqSmallBand<15>, 15, CharT>(gen, distance);
}

TEST_CASE("MultiLCSseqSmallBand")
{
    SECTION("char")
    {
        check_multi_lcs_seq_small_band_all<char>();
    }
    SECTION("uint16_t")
    {
        check_multi_lcs_seq_small_band_all<uint16_t>();
    }
    SECTION("uint32_t")
    {
        check_multi_lcs_seq_small_band_all<uint32_t>();
    }
}
#endif

TEST_CASE("LCSseq with score_cutoff equal to the similarity")
{
    /* The band has to include the diagonal, when it crosses a 64 bit block boundary.
     * This used to return a similarity of 0 / a distance above score_cutoff, since the last
     * block of the band was one too short */
    std::string s1 = std::string(5, 'x') + std::string(127, 'a');
    std::string s2 = std::string(127, 'a') + "z";

    REQUIRE(rapidfuzz::lcs_seq_similarity(s1, s2) == 127);
    REQUIRE(rapidfuzz::lcs_seq_similarity(s1, s2, 127) == 127);
    REQUIRE(rapidfuzz::lcs_seq_distance(s1, s2, 5) == 5);
    REQUIRE(rapidfuzz::CachedLCSseq<char>(s1).similarity(s2, 127) == 127);
}
