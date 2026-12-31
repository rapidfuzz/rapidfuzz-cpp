#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <algorithm>
#include <limits>
#include <random>
#include <rapidfuzz/details/types.hpp>
#include <rapidfuzz/distance/SmithWaterman.hpp>
#include <stdexcept>
#include <string>

#include "../../rapidfuzz_reference/SmithWaterman.hpp"
#include "../common.hpp"

using Catch::Matchers::WithinAbs;
using rapidfuzz::SmithWatermanWeightTable;

template <typename Sentence1, typename Sentence2>
size_t smith_waterman_similarity(const Sentence1& s1, const Sentence2& s2,
                                 SmithWatermanWeightTable weights = {1, -1, -1}, size_t score_cutoff = 0)
{
    size_t res1 = rapidfuzz::smith_waterman_similarity(s1, s2, weights, score_cutoff);
    size_t res2 = rapidfuzz::smith_waterman_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), weights,
                                                       score_cutoff);
    size_t res3 = rapidfuzz::smith_waterman_similarity(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                       make_bidir(s2.begin()), make_bidir(s2.end()), weights,
                                                       score_cutoff);
    rapidfuzz::CachedSmithWaterman<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    size_t res4 = scorer.similarity(s2, score_cutoff);
    size_t res5 = scorer.similarity(s2.begin(), s2.end(), score_cutoff);
    size_t res6 = rapidfuzz::smith_waterman_similarity(s2, s1, weights, score_cutoff);
    size_t res7 = rapidfuzz::smith_waterman_alignment(s1, s2, weights, score_cutoff).score;
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    REQUIRE(res1 == res6);
    REQUIRE(res1 == res7);
    return res1;
}

template <typename Sentence1, typename Sentence2>
size_t smith_waterman_distance(const Sentence1& s1, const Sentence2& s2,
                               SmithWatermanWeightTable weights = {1, -1, -1},
                               size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::smith_waterman_distance(s1, s2, weights, score_cutoff);
    size_t res2 =
        rapidfuzz::smith_waterman_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), weights, score_cutoff);
    size_t res3 = rapidfuzz::smith_waterman_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                     make_bidir(s2.begin()), make_bidir(s2.end()), weights,
                                                     score_cutoff);
    rapidfuzz::CachedSmithWaterman<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    size_t res4 = scorer.distance(s2, score_cutoff);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), score_cutoff);
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    return res1;
}

template <typename Sentence1, typename Sentence2>
double smith_waterman_normalized_distance(const Sentence1& s1, const Sentence2& s2,
                                          SmithWatermanWeightTable weights = {1, -1, -1},
                                          double score_cutoff = 1.0)
{
    double res1 = rapidfuzz::smith_waterman_normalized_distance(s1, s2, weights, score_cutoff);
    double res2 = rapidfuzz::smith_waterman_normalized_distance(s1.begin(), s1.end(), s2.begin(), s2.end(),
                                                                weights, score_cutoff);
    double res3 = rapidfuzz::smith_waterman_normalized_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                                make_bidir(s2.begin()), make_bidir(s2.end()),
                                                                weights, score_cutoff);
    rapidfuzz::CachedSmithWaterman<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    double res4 = scorer.normalized_distance(s2, score_cutoff);
    double res5 = scorer.normalized_distance(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

template <typename Sentence1, typename Sentence2>
double smith_waterman_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                            SmithWatermanWeightTable weights = {1, -1, -1},
                                            double score_cutoff = 0.0)
{
    double res1 = rapidfuzz::smith_waterman_normalized_similarity(s1, s2, weights, score_cutoff);
    double res2 = rapidfuzz::smith_waterman_normalized_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(),
                                                                  weights, score_cutoff);
    double res3 = rapidfuzz::smith_waterman_normalized_similarity(
        make_bidir(s1.begin()), make_bidir(s1.end()), make_bidir(s2.begin()), make_bidir(s2.end()), weights,
        score_cutoff);
    rapidfuzz::CachedSmithWaterman<rapidfuzz::char_type<Sentence1>> scorer(s1, weights);
    double res4 = scorer.normalized_similarity(s2, score_cutoff);
    double res5 = scorer.normalized_similarity(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

template <typename Sentence1, typename Sentence2>
rapidfuzz::ScoreAlignment<size_t> smith_waterman_alignment(const Sentence1& s1, const Sentence2& s2,
                                                           SmithWatermanWeightTable weights = {1, -1, -1},
                                                           size_t score_cutoff = 0)
{
    auto res1 = rapidfuzz::smith_waterman_alignment(s1, s2, weights, score_cutoff);
    auto res2 = rapidfuzz::smith_waterman_alignment(s1.begin(), s1.end(), s2.begin(), s2.end(), weights,
                                                    score_cutoff);
    auto res3 = rapidfuzz::smith_waterman_alignment(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                    make_bidir(s2.begin()), make_bidir(s2.end()), weights,
                                                    score_cutoff);
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    return res1;
}

TEST_CASE("smith_waterman[simple]")
{
    std::string empty = "";
    std::string abc = "abc";
    std::string team = "new york mets";
    std::string game = "the new york mets vs atlanta";
    std::string typo = "the nev york mets vs atlanta";

    REQUIRE(smith_waterman_similarity(empty, empty) == 0);
    REQUIRE(smith_waterman_distance(empty, empty) == 0);
    REQUIRE(smith_waterman_normalized_similarity(empty, empty) == 1.0);
    REQUIRE(smith_waterman_normalized_distance(empty, empty) == 0.0);
    /* the maximum is 0 as well, but the sequences are completely different */
    REQUIRE(smith_waterman_similarity(empty, abc) == 0);
    REQUIRE(smith_waterman_distance(empty, abc) == 0);
    REQUIRE(smith_waterman_distance(abc, empty) == 0);
    REQUIRE(smith_waterman_normalized_similarity(empty, abc) == 0.0);
    REQUIRE(smith_waterman_normalized_similarity(abc, empty) == 0.0);
    REQUIRE(smith_waterman_normalized_distance(empty, abc) == 1.0);
    REQUIRE(smith_waterman_normalized_distance(abc, empty) == 1.0);
    REQUIRE(smith_waterman_similarity(abc, std::string("xyz")) == 0);

    /* the shorter string is part of the longer one */
    REQUIRE(smith_waterman_similarity(team, game) == team.size());
    REQUIRE(smith_waterman_distance(team, game) == 0);
    REQUIRE(smith_waterman_normalized_similarity(team, game) == 1.0);
    REQUIRE(smith_waterman_normalized_distance(team, game) == 0.0);

    /* 12 matches and one mismatch */
    REQUIRE(smith_waterman_similarity(team, typo) == 11);
    REQUIRE_THAT(smith_waterman_normalized_similarity(team, typo), WithinAbs(11.0 / 13.0, 0.0001));
    REQUIRE_THAT(smith_waterman_normalized_distance(team, typo), WithinAbs(2.0 / 13.0, 0.0001));
    REQUIRE(smith_waterman_similarity(team, typo, {2, -1, -1}) == 23);
    /* with a higher penalty, it's better to leave out the part before the mismatch */
    REQUIRE(smith_waterman_similarity(team, typo, {1, -5, -5}) == 10);
}

TEST_CASE("smith_waterman[score_cutoff]")
{
    std::string team = "new york mets";
    std::string typo = "the nev york mets vs atlanta";

    REQUIRE(smith_waterman_similarity(team, typo, {1, -1, -1}, 11) == 11);
    REQUIRE(smith_waterman_similarity(team, typo, {1, -1, -1}, 12) == 0);
    REQUIRE(smith_waterman_similarity(team, typo, {1, -1, -1}, 14) == 0);
    REQUIRE(smith_waterman_distance(team, typo, {1, -1, -1}, 2) == 2);
    REQUIRE(smith_waterman_distance(team, typo, {1, -1, -1}, 1) == 2);
    REQUIRE(smith_waterman_distance(team, typo, {1, -1, -1}, 0) == 1);

    REQUIRE_THAT(smith_waterman_normalized_similarity(team, typo, {1, -1, -1}, 0.8),
                 WithinAbs(11.0 / 13.0, 0.0001));
    REQUIRE(smith_waterman_normalized_similarity(team, typo, {1, -1, -1}, 0.9) == 0.0);
    REQUIRE_THAT(smith_waterman_normalized_distance(team, typo, {1, -1, -1}, 0.2),
                 WithinAbs(2.0 / 13.0, 0.0001));
    REQUIRE(smith_waterman_normalized_distance(team, typo, {1, -1, -1}, 0.1) == 1.0);

    /* two empty sequences are equal and exactly one is completely different, also with a score_cutoff */
    std::string empty = "";
    REQUIRE(smith_waterman_distance(empty, team, {1, -1, -1}, 0) == 0);
    REQUIRE(smith_waterman_normalized_similarity(empty, team, {1, -1, -1}, 0.5) == 0.0);
    REQUIRE(smith_waterman_normalized_distance(empty, team, {1, -1, -1}, 1.0) == 1.0);
    REQUIRE(smith_waterman_normalized_similarity(empty, empty, {1, -1, -1}, 1.0) == 1.0);
    REQUIRE(smith_waterman_normalized_distance(empty, empty, {1, -1, -1}, 0.0) == 0.0);
}

TEST_CASE("smith_waterman[alignment]")
{
    std::string team = "new york mets";
    std::string game = "the new york mets vs atlanta";
    using Alignment = rapidfuzz::ScoreAlignment<size_t>;

    REQUIRE(smith_waterman_alignment(team, game) == Alignment(13, 0, 13, 4, 17));
    REQUIRE(smith_waterman_alignment(game, team) == Alignment(13, 4, 17, 0, 13));
    REQUIRE(smith_waterman_alignment(team, game, {1, -1, -1}, 14) == Alignment(0, 0, 0, 0, 0));
    REQUIRE(smith_waterman_alignment(std::string("ab"), std::string("xy")) == Alignment(0, 0, 0, 0, 0));
    /* "ab" occurs twice, and the first one is returned */
    REQUIRE(smith_waterman_alignment(std::string("ab"), std::string("ab ab")) == Alignment(2, 0, 2, 0, 2));
}

TEST_CASE("smith_waterman[alignment ties]")
{
    std::string ab = "ab";
    std::string ba = "ba";
    std::string abab = "abab";
    std::string aaba = "aaba";
    std::string abba = "abba";
    using Alignment = rapidfuzz::ScoreAlignment<size_t>;

    /* both occurrences of "ab" end at the same position of s2, and the first one of s1 is returned */
    REQUIRE(smith_waterman_alignment(std::string("ab ab"), ab) == Alignment(2, 0, 2, 0, 2));
    /* "b" ends first in "ba" and "a" ends first in "ab", so swapping the strings doesn't swap the parts */
    REQUIRE(smith_waterman_alignment(ab, ba) == Alignment(1, 1, 2, 0, 1));
    REQUIRE(smith_waterman_alignment(ba, ab) == Alignment(1, 1, 2, 0, 1));

    /* a mismatch is preferred over skipping a character of s2, which would align "aba" and "abba" */
    REQUIRE(smith_waterman_alignment(aaba, abba, {2, -1, -1}) == Alignment(5, 0, 4, 0, 4));
    /* and over skipping a character of s1, which would align "abba" and "aba" */
    REQUIRE(smith_waterman_alignment(abba, aaba, {2, -1, -1}) == Alignment(5, 0, 4, 0, 4));
    /* skipping a character of s1 is preferred over skipping one of s2, which would align "bab" and "baab" */
    REQUIRE(smith_waterman_alignment(abab, std::string("baab"), {2, -1, -1}) == Alignment(5, 0, 4, 1, 4));
    /* the mismatch at the start scores 0, so it is not part of the alignment */
    REQUIRE(smith_waterman_alignment(std::string("xab"), std::string("yab"), {1, 0, -1}) ==
            Alignment(2, 1, 3, 1, 3));
}

TEST_CASE("smith_waterman[weights]")
{
    std::string empty = "";
    std::string ab = "ab";
    std::string ba = "ba";
    SmithWatermanWeightTable costs = {1, 1, 1};

    /* the default weights of the Levenshtein distance are costs, which are not valid as scores */
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_distance(ab, ba, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(ab, ba, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_distance(ab, ba, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_similarity(ab, ba, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_alignment(ab, ba, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::CachedSmithWaterman<char>(ab, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::CachedSmithWaterman<char>(ab.begin(), ab.end(), costs),
                      std::invalid_argument);
    /* also when there is nothing to calculate */
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(empty, empty, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_distance(empty, ab, costs), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_similarity(ab, empty, costs),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(ab, ba, {0, -1, -1}), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(ab, ba, {-1, -1, -1}), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(ab, ba, {1, 1, -1}), std::invalid_argument);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(ab, ba, {1, -1, 1}), std::invalid_argument);

    /* the scores are calculated as int64_t, so the largest weights do not overflow */
    int32_t max = std::numeric_limits<int32_t>::max();
    int32_t min = std::numeric_limits<int32_t>::min();
    SmithWatermanWeightTable largest = {max, min, min};
    REQUIRE(::smith_waterman_similarity(ab, ab, largest) == 2 * static_cast<size_t>(max));
    REQUIRE(::smith_waterman_similarity(ab, ba, largest) == static_cast<size_t>(max));
    REQUIRE(::smith_waterman_similarity(ab, std::string("cb"), largest) == static_cast<size_t>(max));
    REQUIRE(::smith_waterman_similarity(ab, std::string("acb"), largest) == static_cast<size_t>(max));
    REQUIRE(::smith_waterman_distance(ab, ba, largest) == static_cast<size_t>(max));
    REQUIRE(::smith_waterman_normalized_similarity(ab, ba, largest) == 0.5);

    /* the result type is size_t, so a maximum that does not fit into it is rejected */
    size_t len = std::numeric_limits<size_t>::max() / 3;
    REQUIRE(rapidfuzz::detail::smith_waterman_maximum(len, len + 1, {3, -1, -1}) == len * 3);
    REQUIRE_THROWS_AS(rapidfuzz::detail::smith_waterman_maximum(len + 1, len + 1, {3, -1, -1}),
                      std::overflow_error);
#if SIZE_MAX == UINT32_MAX
    std::string abc = "abc";
    rapidfuzz::CachedSmithWaterman<char> scorer(abc, largest);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_distance(abc, abc, largest), std::overflow_error);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_similarity(abc, abc, largest), std::overflow_error);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_distance(abc, abc, largest), std::overflow_error);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_normalized_similarity(abc, abc, largest),
                      std::overflow_error);
    REQUIRE_THROWS_AS(rapidfuzz::smith_waterman_alignment(abc, abc, largest), std::overflow_error);
    REQUIRE_THROWS_AS(scorer.distance(abc), std::overflow_error);
    REQUIRE_THROWS_AS(scorer.similarity(abc), std::overflow_error);
    REQUIRE_THROWS_AS(scorer.normalized_distance(abc), std::overflow_error);
    REQUIRE_THROWS_AS(scorer.normalized_similarity(abc), std::overflow_error);
#endif
}

TEST_CASE("smith_waterman[early_exit]")
{
    using Alignment = rapidfuzz::ScoreAlignment<size_t>;

    /* full containment hits maximum early (start, middle, end) */
    std::string needle = "abcd";
    REQUIRE(::smith_waterman_similarity(needle, std::string("abcdxxxxxx")) == 4);
    REQUIRE(::smith_waterman_similarity(needle, std::string("xxxabcdxxx")) == 4);
    REQUIRE(::smith_waterman_similarity(needle, std::string("xxxxxxabcd")) == 4);
    REQUIRE(::smith_waterman_similarity(needle, std::string("abcdxxabcd"), {3, -2, -1}) == 12);
    REQUIRE(::smith_waterman_alignment(needle, std::string("xxabcdxxabcd"), {3, -2, -1}) ==
            Alignment(12, 0, 4, 2, 6));

    /* peak score reached early, followed by non-matching tail where row_best drops */
    std::string s1 = "abcdefgh";
    std::string s2 = "xxabcdefzzzzzzzzzzzz";
    /* similarity is 6 ("abcdef"); cutoff just below, equal, and just above */
    REQUIRE(::smith_waterman_similarity(s1, s2, {1, -1, -1}, 5) == 6);
    REQUIRE(::smith_waterman_similarity(s1, s2, {1, -1, -1}, 6) == 6);
    REQUIRE(::smith_waterman_similarity(s1, s2, {1, -1, -1}, 7) == 0);
    REQUIRE(::smith_waterman_alignment(s1, s2, {1, -1, -1}, 5) == Alignment(6, 0, 6, 2, 8));
    REQUIRE(::smith_waterman_alignment(s1, s2, {1, -1, -1}, 6) == Alignment(6, 0, 6, 2, 8));
    REQUIRE(::smith_waterman_alignment(s1, s2, {1, -1, -1}, 7) == Alignment(0, 0, 0, 0, 0));

    /* custom weights: best >= score_cutoff early while row_best + rows_left * match < score_cutoff */
    SmithWatermanWeightTable w = {5, -4, -3};
    std::string q = "abcdef";
    std::string c = "abcdxxxxxxxx";
    REQUIRE(::smith_waterman_similarity(q, c, w, 0) == 20);
    REQUIRE(::smith_waterman_similarity(q, c, w, 19) == 20);
    REQUIRE(::smith_waterman_similarity(q, c, w, 20) == 20);
    REQUIRE(::smith_waterman_similarity(q, c, w, 21) == 0);
    REQUIRE(::smith_waterman_similarity(q, c, w, 25) == 0);
    REQUIRE(::smith_waterman_similarity(q, c, w, 31) == 0);

    /* Four rows remain initially: an uncapped product would wrap on 32-bit size_t. */
    SmithWatermanWeightTable large = {1 << 30, -1, -1};
    size_t full_score = 2 * static_cast<size_t>(large.match);
    REQUIRE(::smith_waterman_similarity(std::string("ab"), std::string("xxxxab"), large, full_score) ==
            full_score);
    REQUIRE(::smith_waterman_alignment(std::string("ab"), std::string("xxxxab"), large, full_score) ==
            Alignment(full_score, 0, 2, 4, 6));

    /* zero-penalty mismatch/gap weights */
    REQUIRE(::smith_waterman_similarity(std::string("ab"), std::string("axby"), {2, 0, 0}, 4) == 4);
    REQUIRE(::smith_waterman_similarity(std::string("ab"), std::string("axyz"), {2, 0, 0}, 3) == 0);
}

TEST_CASE("smith_waterman[random]")
{
    const SmithWatermanWeightTable tables[] = {{1, -1, -1}, {2, -1, -1}, {5, -4, -3}, {1, 0, -1}, {1, 0, 0}};
    std::mt19937 gen(175);

    for (int i = 0; i < 2000; ++i) {
        std::uniform_int_distribution<size_t> len_dist(0, 80);
        std::uniform_int_distribution<int> char_dist(0, (i % 2) ? 1 : 3);
        std::string s1(len_dist(gen), ' ');
        std::string s2(len_dist(gen), ' ');
        for (auto& ch : s1)
            ch = static_cast<char>('a' + char_dist(gen));
        for (auto& ch : s2)
            ch = static_cast<char>('a' + char_dist(gen));

        SmithWatermanWeightTable w = tables[i % 5];
        size_t sim = rapidfuzz_reference::smith_waterman_similarity(s1, s2, {w.match, w.mismatch, w.gap});
        REQUIRE(::smith_waterman_similarity(s1, s2, w) == sim);
        REQUIRE(::smith_waterman_similarity(s1, s2, w, sim) == sim);
        REQUIRE(::smith_waterman_similarity(s1, s2, w, sim + 1) == 0);

        /* the maximum matches all of the shorter string. For a maximum of 0 only equal lengths are similar */
        size_t maximum = static_cast<size_t>(w.match) * std::min(s1.size(), s2.size());
        double norm_sim = (maximum != 0) ? static_cast<double>(sim) / static_cast<double>(maximum)
                                         : ((s1.size() == s2.size()) ? 1.0 : 0.0);
        REQUIRE(::smith_waterman_distance(s1, s2, w) == maximum - sim);
        REQUIRE_THAT(::smith_waterman_normalized_similarity(s1, s2, w), WithinAbs(norm_sim, 0.0001));
        REQUIRE_THAT(::smith_waterman_normalized_distance(s1, s2, w), WithinAbs(1.0 - norm_sim, 0.0001));

        /* the returned parts have to result in the same score */
        auto res = ::smith_waterman_alignment(s1, s2, w);
        std::string part1 = s1.substr(res.src_start, res.src_end - res.src_start);
        std::string part2 = s2.substr(res.dest_start, res.dest_end - res.dest_start);
        REQUIRE(::smith_waterman_similarity(part1, part2, w) == sim);
    }
}
