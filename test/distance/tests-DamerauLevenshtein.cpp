#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <random>
#include <rapidfuzz/details/Range.hpp>
#include <rapidfuzz/details/types.hpp>
#include <string>

#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/distance/DamerauLevenshtein.hpp>

#include "../../rapidfuzz_reference/DamerauLevenshtein.hpp"
#include "../common.hpp"

using Catch::Matchers::WithinAbs;

template <typename Sentence1, typename Sentence2>
size_t damerau_levenshtein_distance(const Sentence1& s1, const Sentence2& s2,
                                    size_t max = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::damerau_levenshtein_distance(s1, s2, max);
    size_t res2 = rapidfuzz::damerau_levenshtein_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::damerau_levenshtein_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                                          make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedDamerauLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.distance(s2, max);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), max);
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    return res1;
}

template <typename Sentence1, typename Sentence2>
size_t damerau_levenshtein_similarity(const Sentence1& s1, const Sentence2& s2, size_t max = 0)
{
    size_t res1 = rapidfuzz::damerau_levenshtein_similarity(s1, s2, max);
    size_t res2 = rapidfuzz::damerau_levenshtein_similarity(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::damerau_levenshtein_similarity(
        make_bidir(s1.begin()), make_bidir(s1.end()), make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedDamerauLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.similarity(s2, max);
    size_t res5 = scorer.similarity(s2.begin(), s2.end(), max);
    REQUIRE(res1 == res2);
    REQUIRE(res1 == res3);
    REQUIRE(res1 == res4);
    REQUIRE(res1 == res5);
    return res1;
}

template <typename Sentence1, typename Sentence2>
double damerau_levenshtein_normalized_distance(const Sentence1& s1, const Sentence2& s2,
                                               double score_cutoff = 1.0)
{
    double res1 = rapidfuzz::damerau_levenshtein_normalized_distance(s1, s2, score_cutoff);
    double res2 = rapidfuzz::damerau_levenshtein_normalized_distance(s1.begin(), s1.end(), s2.begin(),
                                                                     s2.end(), score_cutoff);
    double res3 = rapidfuzz::damerau_levenshtein_normalized_distance(
        make_bidir(s1.begin()), make_bidir(s1.end()), make_bidir(s2.begin()), make_bidir(s2.end()),
        score_cutoff);
    rapidfuzz::CachedDamerauLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1);
    double res4 = scorer.normalized_distance(s2, score_cutoff);
    double res5 = scorer.normalized_distance(s2.begin(), s2.end(), score_cutoff);
    REQUIRE_THAT(res1, WithinAbs(res2, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res3, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res4, 0.0001));
    REQUIRE_THAT(res1, WithinAbs(res5, 0.0001));
    return res1;
}

template <typename Sentence1, typename Sentence2>
double damerau_levenshtein_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                                 double score_cutoff = 0.0)
{
    double res1 = rapidfuzz::damerau_levenshtein_normalized_similarity(s1, s2, score_cutoff);
    double res2 = rapidfuzz::damerau_levenshtein_normalized_similarity(s1.begin(), s1.end(), s2.begin(),
                                                                       s2.end(), score_cutoff);
    double res3 = rapidfuzz::damerau_levenshtein_normalized_similarity(
        make_bidir(s1.begin()), make_bidir(s1.end()), make_bidir(s2.begin()), make_bidir(s2.end()),
        score_cutoff);
    rapidfuzz::CachedDamerauLevenshtein<rapidfuzz::char_type<Sentence1>> scorer(s1);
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
    std::string test = "aaaa";
    std::wstring no_suffix = L"aaa";
    std::string no_suffix2 = "aaab";
    std::string swapped1 = "abaa";
    std::string swapped2 = "baaa";
    std::string replace_all = "bbbb";

    SECTION("damerau levenshtein calculates correct distances")
    {
        REQUIRE(damerau_levenshtein_distance(test, test) == 0);
        REQUIRE(damerau_levenshtein_distance(test, no_suffix) == 1);
        REQUIRE(damerau_levenshtein_distance(swapped1, swapped2) == 1);
        REQUIRE(damerau_levenshtein_distance(test, no_suffix2) == 1);
        REQUIRE(damerau_levenshtein_distance(test, replace_all) == 4);

        {
            std::string s1 = "CA";
            std::string s2 = "ABC";
            REQUIRE(damerau_levenshtein_distance(s1, s2) == 2);
        }
    }

    SECTION("weighted levenshtein calculates correct ratios")
    {
        REQUIRE(damerau_levenshtein_normalized_similarity(test, test) == 1.0);
        REQUIRE_THAT(damerau_levenshtein_normalized_similarity(test, no_suffix), WithinAbs(0.75, 0.0001));
        REQUIRE_THAT(damerau_levenshtein_normalized_similarity(swapped1, swapped2), WithinAbs(0.75, 0.0001));
        REQUIRE_THAT(damerau_levenshtein_normalized_similarity(test, no_suffix2), WithinAbs(0.75, 0.0001));
        REQUIRE(damerau_levenshtein_normalized_similarity(test, replace_all) == 0.0);

        {
            std::string s1 = "CA";
            std::string s2 = "ABC";
            REQUIRE_THAT(damerau_levenshtein_normalized_similarity(s1, s2), WithinAbs(0.33333, 0.0001));
        }
    }
}

namespace {
/* every score_cutoff has to produce the reference distance (or cutoff + 1) */
void check_all_cutoffs(const std::string& s1, const std::string& s2)
{
    size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
    size_t maxlen = std::max(s1.size(), s2.size());
    for (size_t cutoff = 0; cutoff <= maxlen + 2; ++cutoff) {
        size_t expected = reference <= cutoff ? reference : cutoff + 1;
        size_t result = rapidfuzz::damerau_levenshtein_distance(s1, s2, cutoff);
        INFO("s1 = " << s1 << ", s2 = " << s2 << ", cutoff = " << cutoff);
        REQUIRE(result == expected);
    }
    INFO("s1 = " << s1 << ", s2 = " << s2 << " (no cutoff)");
    REQUIRE(rapidfuzz::damerau_levenshtein_distance(s1, s2) == reference);
}
} // namespace

TEST_CASE("DamerauLevenshtein banded transpositions")
{
    SECTION("transpositions with intermediate edits near the band edge")
    {
        check_all_cutoffs("CA", "ABC");
        check_all_cutoffs("ABC", "CA");
        check_all_cutoffs("xxxxab", "baxxxx");
        check_all_cutoffs("abxxxx", "xxxxba");
        check_all_cutoffs("a" + std::string(10, 'x') + "b", "b" + std::string(10, 'x') + "a");
        check_all_cutoffs("ab" + std::string(20, 'x'), std::string(20, 'x') + "ba");
        check_all_cutoffs("ca" + std::string(8, 'y') + "abc", "abc" + std::string(8, 'y') + "ca");
        check_all_cutoffs("abcdefgh", "badcfehg");
        check_all_cutoffs("", "abc");
        check_all_cutoffs("abc", "");
    }

    SECTION("exhaustive over all strings of a small alphabet")
    {
        std::vector<std::string> all = {""};
        for (size_t len = 1; len <= 5; ++len) {
            size_t count = 1;
            for (size_t i = 0; i < len; ++i)
                count *= 3;
            for (size_t n = 0; n < count; ++n) {
                std::string str;
                size_t v = n;
                for (size_t i = 0; i < len; ++i, v /= 3)
                    str += static_cast<char>('a' + v % 3);
                all.push_back(str);
            }
        }
        for (const auto& a : all)
            for (const auto& b : all)
                check_all_cutoffs(a, b);
    }

    SECTION("random strings, small alphabets to force many transpositions and repeated characters")
    {
        std::mt19937 engine(1234);
        for (int iter = 0; iter < 20000; ++iter) {
            size_t alphabet = 2 + engine() % 3;
            auto gen = [&](size_t len) {
                std::string str;
                for (size_t i = 0; i < len; ++i)
                    str += static_cast<char>('a' + engine() % alphabet);
                return str;
            };
            std::string s1 = gen(engine() % 40);
            /* mostly similar strings, so the distance stays inside the band */
            std::string s2 = s1;
            if (engine() % 4 == 0) {
                s2 = gen(engine() % 40);
            }
            else {
                size_t edits = engine() % 8;
                for (size_t e = 0; e < edits; ++e) {
                    size_t kind = engine() % 4;
                    size_t pos = s2.empty() ? 0 : engine() % s2.size();
                    if (kind == 0 && !s2.empty())
                        s2.erase(pos, 1);
                    else if (kind == 1)
                        s2.insert(pos, 1, static_cast<char>('a' + engine() % alphabet));
                    else if (kind == 2 && !s2.empty())
                        s2[pos] = static_cast<char>('a' + engine() % alphabet);
                    else if (s2.size() > 1) {
                        /* transposition of characters that are a few positions apart */
                        size_t other = std::min(s2.size() - 1, pos + 1 + engine() % 4);
                        std::swap(s2[pos], s2[other]);
                    }
                }
            }
            check_all_cutoffs(s1, s2);
        }
    }

    SECTION("few edits, mostly transpositions, cutoff at the distance (narrow bands with odd width)")
    {
        /* a band that is one cell too narrow is only visible for a small fraction of the inputs, so this
         * has to check many pairs. Only the cutoffs next to the real distance are checked. */
        std::mt19937 engine(5);
        for (int iter = 0; iter < 150000; ++iter) {
            size_t alphabet = 2 + engine() % 3;
            auto gen = [&](size_t len) {
                std::string str;
                for (size_t i = 0; i < len; ++i)
                    str += static_cast<char>('a' + engine() % alphabet);
                return str;
            };
            std::string s1 = gen(10 + engine() % 20);
            std::string s2 = s1;
            for (size_t e = 0, n = 1 + engine() % 4; e < n; ++e) {
                size_t pos = engine() % (s2.size() - 1);
                size_t other = std::min(s2.size() - 1, pos + 1 + engine() % 6);
                if (engine() % 3)
                    std::swap(s2[pos], s2[other]);
                else if (engine() % 2)
                    s2.erase(pos, 1);
                else
                    s2.insert(pos, 1, static_cast<char>('a' + engine() % alphabet));
            }
            size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
            for (size_t cutoff : {reference - 1, reference, reference + 1}) {
                size_t expected = reference <= cutoff ? reference : cutoff + 1;
                size_t result = rapidfuzz::damerau_levenshtein_distance(s1, s2, cutoff);
                INFO("s1 = " << s1 << ", s2 = " << s2 << ", cutoff = " << cutoff);
                REQUIRE(result == expected);
            }
        }
    }

    SECTION("long strings")
    {
        std::mt19937 engine(99);
        for (int iter = 0; iter < 20; ++iter) {
            std::string s1;
            for (int i = 0; i < 300; ++i)
                s1 += static_cast<char>('a' + engine() % 4);
            std::string s2 = s1;
            for (int e = 0; e < 10; ++e) {
                size_t pos = engine() % (s2.size() - 5);
                std::swap(s2[pos], s2[pos + 1 + engine() % 4]);
                if (engine() % 3 == 0) s2.erase(engine() % s2.size(), 1);
            }
            size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
            for (size_t cutoff : {size_t(0), size_t(1), size_t(3), size_t(8), reference - 1, reference,
                                  reference + 1, size_t(100), size_t(1000)})
            {
                size_t expected = reference <= cutoff ? reference : cutoff + 1;
                REQUIRE(rapidfuzz::damerau_levenshtein_distance(s1, s2, cutoff) == expected);
            }
        }
    }
}

TEST_CASE("DamerauLevenshtein OSA bound")
{
    SECTION("OSA <= 2 early exit (short and long)")
    {
        std::string long_base(80, 'x');
        for (size_t i = 0; i < long_base.size(); ++i)
            long_base[i] = static_cast<char>('a' + (i % 7));

        std::string long_one_swap = long_base;
        std::swap(long_one_swap[10], long_one_swap[11]);

        std::string long_two_edits = long_base;
        std::swap(long_two_edits[5], long_two_edits[6]);
        long_two_edits[70] = 'z';

        struct Case {
            std::string s1;
            std::string s2;
            size_t expected;
        };
        std::vector<Case> cases = {
            {"", "", 0},
            {"abcdef", "abcdef", 0},
            {long_base, long_base, 0},
            {"abcdef", "abdcef", 1},
            {"abcdef", "abcde", 1},
            {"abcdef", "abxdef", 1},
            {"abcdef", "abdcfe", 2},
            {"abcdef", "axcdyf", 2},
            {long_base, long_one_swap, 1},
            {long_base, long_two_edits, 2},
        };

        for (const auto& tc : cases) {
            REQUIRE(rapidfuzz::osa_distance(tc.s1, tc.s2) == tc.expected);
            for (size_t cutoff : {size_t(0), size_t(1), size_t(2), size_t(3)}) {
                size_t expected = tc.expected <= cutoff ? tc.expected : cutoff + 1;
                REQUIRE(damerau_levenshtein_distance(tc.s1, tc.s2, cutoff) == expected);
            }
            REQUIRE(damerau_levenshtein_distance(tc.s1, tc.s2) == tc.expected);
        }
    }

    SECTION("transposition cases where DL < OSA and score_cutoff around OSA")
    {
        std::string long_mid(70, 'z');
        struct Case {
            std::string s1;
            std::string s2;
            size_t expected_dl;
            size_t expected_osa;
        };
        std::vector<Case> cases = {
            {"CA", "ABC", 2, 3},
            {"ABC", "CA", 2, 3},
            {"ca" + long_mid + "ca", "abc" + long_mid + "abc", 4, 6},
            {"ca" + long_mid + "xy", "abc" + long_mid + "yx", 3, 4},
        };

        for (const auto& tc : cases) {
            REQUIRE(rapidfuzz::osa_distance(tc.s1, tc.s2) == tc.expected_osa);
            REQUIRE(rapidfuzz_reference::damerau_levenshtein_distance(tc.s1, tc.s2) == tc.expected_dl);

            std::vector<size_t> cutoffs = {0,
                                           1,
                                           2,
                                           tc.expected_dl - 1,
                                           tc.expected_dl,
                                           tc.expected_dl + 1,
                                           tc.expected_osa - 1,
                                           tc.expected_osa,
                                           tc.expected_osa + 1};
            for (size_t cutoff : cutoffs) {
                size_t expected = tc.expected_dl <= cutoff ? tc.expected_dl : cutoff + 1;
                INFO("s1.size=" << tc.s1.size() << " cutoff=" << cutoff);
                REQUIRE(damerau_levenshtein_distance(tc.s1, tc.s2, cutoff) == expected);
            }
            REQUIRE(damerau_levenshtein_distance(tc.s1, tc.s2) == tc.expected_dl);
        }
    }
}

TEST_CASE("DamerauLevenshtein editops")
{
    auto check = [](const std::string& s1, const std::string& s2) {
        INFO("s1 = " << s1 << ", s2 = " << s2);
        rapidfuzz::Editops ops = rapidfuzz::damerau_levenshtein_editops(s1, s2);
        /* every operation (including a transposition) costs 1 */
        REQUIRE(ops.size() == rapidfuzz_reference::damerau_levenshtein_distance(s1, s2));
        REQUIRE(ops.get_src_len() == s1.size());
        REQUIRE(ops.get_dest_len() == s2.size());
        REQUIRE(ops.apply<std::basic_string<char>>(s1, s2) == s2);

        /* editops are sorted */
        for (size_t i = 1; i < ops.size(); ++i) {
            REQUIRE(ops[i - 1].src_pos <= ops[i].src_pos);
            REQUIRE(ops[i - 1].dest_pos <= ops[i].dest_pos);
        }

        rapidfuzz::Opcodes opcodes(ops);
        REQUIRE(opcodes.apply<std::basic_string<char>>(s1, s2) == s2);
        REQUIRE(rapidfuzz::Editops(opcodes) == ops);
        REQUIRE(ops.inverse().apply<std::basic_string<char>>(s2, s1) == s1);
    };

    SECTION("examples")
    {
        check("", "");
        check("a", "");
        check("", "ab");
        check("ab", "ba");
        check("abc", "bac");
        check("axb", "ba");
        check("ab", "bxa");
        check("ca", "abc");
        check("abcd", "badc");
        check("a cat", "an abct");
    }

    SECTION("transposition is returned")
    {
        auto ops = rapidfuzz::damerau_levenshtein_editops(std::string("abcd"), std::string("acbd"));
        REQUIRE(ops.size() == 1);
        REQUIRE(ops[0].type == rapidfuzz::EditType::Transpose);
        REQUIRE(ops[0].src_pos == 1);
        REQUIRE(ops[0].src_pos2 == 2);
    }

    SECTION("random strings")
    {
        std::mt19937 engine(12345);
        for (int iter = 0; iter < 40000; ++iter) {
            size_t alphabet = 2 + engine() % 4;
            auto gen = [&](size_t len) {
                std::string str;
                for (size_t i = 0; i < len; ++i)
                    str += static_cast<char>('a' + engine() % alphabet);
                return str;
            };
            check(gen(engine() % 12), gen(engine() % 12));
        }
    }

    SECTION("similar strings")
    {
        std::mt19937 engine(54321);
        for (int iter = 0; iter < 20000; ++iter) {
            size_t alphabet = 2 + engine() % 4;
            std::string s1;
            for (size_t i = 0, len = 2 + engine() % 40; i < len; ++i)
                s1 += static_cast<char>('a' + engine() % alphabet);
            std::string s2 = s1;
            for (size_t e = 0, n = 1 + engine() % 5; e < n && s2.size() > 2; ++e) {
                size_t pos = engine() % (s2.size() - 1);
                size_t other = std::min(s2.size() - 1, pos + 1 + engine() % 6);
                if (engine() % 3)
                    std::swap(s2[pos], s2[other]);
                else if (engine() % 2)
                    s2.erase(pos, 1);
                else
                    s2.insert(pos, 1, static_cast<char>('a' + engine() % alphabet));
            }
            check(s1, s2);
        }
    }

    SECTION("long strings")
    {
        std::mt19937 engine(777);
        for (int iter = 0; iter < 300; ++iter) {
            size_t alphabet = 2 + engine() % 6;
            std::string s1;
            for (size_t i = 0, len = 100 + engine() % 300; i < len; ++i)
                s1 += static_cast<char>('a' + engine() % alphabet);
            std::string s2 = s1;
            for (size_t e = 0, n = 1 + engine() % 40; e < n && s2.size() > 8; ++e) {
                size_t pos = engine() % (s2.size() - 8);
                size_t other = pos + 1 + engine() % 7;
                switch (engine() % 4) {
                case 0:
                case 1: std::swap(s2[pos], s2[other]); break;
                case 2: s2.erase(pos, 1); break;
                default: s2.insert(pos, 1, static_cast<char>('a' + engine() % alphabet)); break;
                }
            }
            check(s1, s2);
        }
    }
}
