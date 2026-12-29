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
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiDamerauLevenshteinShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiDamerauLevenshteinShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiDamerauLevenshteinShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiDamerauLevenshteinShort<64> simd_scorer(1);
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
    rapidfuzz::CachedDamerauLevenshtein<char> cached(s1);
    for (size_t cutoff = 0; cutoff <= maxlen + 2; ++cutoff) {
        size_t expected = reference <= cutoff ? reference : cutoff + 1;
        size_t result = rapidfuzz::damerau_levenshtein_distance(s1, s2, cutoff);
        INFO("s1 = " << s1 << ", s2 = " << s2 << ", cutoff = " << cutoff);
        REQUIRE(result == expected);
        REQUIRE(cached.distance(s2, cutoff) == expected);
    }
    INFO("s1 = " << s1 << ", s2 = " << s2 << " (no cutoff)");
    REQUIRE(rapidfuzz::damerau_levenshtein_distance(s1, s2) == reference);
    REQUIRE(cached.distance(s2) == reference);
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

namespace {
template <typename Str>
void check_bitparallel(const Str& s1, const Str& s2)
{
    if (s1.empty() || s2.empty()) return;
    size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
    auto r1 = rapidfuzz::detail::make_range(s1);
    auto r2 = rapidfuzz::detail::make_range(s2);
    INFO("len1 = " << s1.size() << ", len2 = " << s2.size());
    REQUIRE(rapidfuzz::detail::damerau_levenshtein_bitparallel(r1, r2) == reference);
    if (s1.size() <= 64) {
        REQUIRE(rapidfuzz::detail::damerau_levenshtein_bitparallel_word(
                    rapidfuzz::detail::PatternMatchVector(r1), s1.size(), r2) == reference);
    }
    /* the block kernel is also valid for short patterns */
    rapidfuzz::detail::BlockPatternMatchVector PM(r1);
    REQUIRE(rapidfuzz::detail::damerau_levenshtein_bitparallel_block(PM, s1.size(), r2) == reference);

    /* Ukkonen band: cutoffs around the distance and a few others have to give the reference or cutoff + 1 */
    std::vector<size_t> cutoffs = {0, 1, 2, 3, reference / 2, reference + 2, reference + 70};
    if (reference > 0) cutoffs.push_back(reference - 1);
    cutoffs.push_back(reference);
    cutoffs.push_back(reference + 1);
    for (size_t cutoff : cutoffs) {
        size_t expected = reference <= cutoff ? reference : cutoff + 1;
        INFO("cutoff = " << cutoff << ", reference = " << reference);
        REQUIRE(rapidfuzz::detail::damerau_levenshtein_bitparallel_block(PM, s1.size(), r2, cutoff) ==
                expected);
        /* the single word kernel ignores the cutoff, a value above the cutoff is sufficient */
        size_t result = rapidfuzz::detail::damerau_levenshtein_bitparallel(r1, r2, cutoff);
        REQUIRE((reference <= cutoff ? result == reference : result > cutoff));
    }
}

template <typename CharT>
std::basic_string<CharT> random_edits(std::mt19937& engine, std::basic_string<CharT> s, size_t alphabet,
                                      size_t max_edits)
{
    auto rnd_char = [&]() { return static_cast<CharT>(1 + engine() % alphabet); };
    for (size_t e = 0, n = engine() % (max_edits + 1); e < n && s.size() > 1; ++e) {
        size_t pos = engine() % s.size();
        switch (engine() % 6) {
        case 0: s.erase(pos, 1); break;
        case 1: s.insert(pos, 1, rnd_char()); break;
        case 2: s[pos] = rnd_char(); break;
        case 3: std::swap(s[pos], s[std::min(s.size() - 1, pos + 1)]); break;
        /* transposition with intermediate characters, which often crosses a block boundary */
        case 4: std::swap(s[pos], s[std::min(s.size() - 1, pos + 2 + engine() % 80)]); break;
        default: std::swap(s[pos], s[std::min(s.size() - 1, pos + 1 + engine() % 8)]); break;
        }
    }
    return s;
}
} // namespace

TEST_CASE("DamerauLevenshtein bit-parallel")
{
    SECTION("transpositions across block boundaries")
    {
        for (size_t len : std::initializer_list<size_t>{63, 64, 65, 127, 128, 129, 192, 200}) {
            for (size_t gap : std::initializer_list<size_t>{0, 1, 2, 5, 63, 64, 65}) {
                size_t step = 1;
                for (size_t start = 0; start + gap + 2 <= len; start += step) {
                    step = (start < 60 || start + 70 > len) ? 1 : 29;
                    std::string s1;
                    for (size_t i = 0; i < len; ++i)
                        s1 += static_cast<char>('c' + i % 20);
                    std::string s2 = s1;
                    std::swap(s2[start], s2[start + gap + 1]);
                    check_bitparallel(s1, s2);
                    check_bitparallel(s2, s1);
                    /* additionally an insertion in front, so both are offset against each other */
                    check_bitparallel(s1, "x" + s2);
                    check_bitparallel(s1.substr(1), s2);
                }
            }
        }
    }

    SECTION("random strings with small alphabets")
    {
        std::mt19937 engine(2024);
        for (int iter = 0; iter < 20000; ++iter) {
            size_t alphabet = 2 + engine() % 5;
            size_t len = engine() % 3 ? 1 + engine() % 70 : 1 + engine() % 300;
            std::string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char>('a' + engine() % alphabet);
            std::string s2;
            if (engine() % 5 == 0) {
                for (size_t i = 0, n = 1 + engine() % 300; i < n; ++i)
                    s2 += static_cast<char>('a' + engine() % alphabet);
            }
            else
                s2 = random_edits(engine, s1, alphabet, 12);
            check_bitparallel(s1, s2);
            check_bitparallel(s2, s1);
        }
    }

    SECTION("long similar strings with many edits (narrow band, blocks entering / leaving the band)")
    {
        std::mt19937 engine(99);
        for (int iter = 0; iter < 3000; ++iter) {
            size_t alphabet = 2 + engine() % 20;
            size_t len = 65 + engine() % 700;
            std::string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char>('a' + engine() % alphabet);
            std::string s2 = random_edits(engine, s1, alphabet, 1 + engine() % 60);
            check_bitparallel(s1, s2);
            check_bitparallel(s2, s1);
        }
    }

    SECTION("wide characters and hash collisions in the pattern match vector")
    {
        std::mt19937 engine(7);
        for (int iter = 0; iter < 3000; ++iter) {
            size_t alphabet = 2 + engine() % 6;
            size_t len = 1 + engine() % 220;
            std::u32string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char32_t>(engine() % alphabet) * 1000003u + 300u;
            std::u32string s2 = random_edits(engine, s1, alphabet, 10);
            /* characters have to stay inside the used alphabet */
            for (auto& ch : s2)
                if (ch < 300u) ch = 300u;
            check_bitparallel(s1, s2);
        }
    }

    SECTION("exact 64 / 128 character patterns, fully different and identical strings")
    {
        for (size_t len : std::initializer_list<size_t>{64, 128}) {
            std::string a(len, 'a');
            std::string b(len, 'b');
            check_bitparallel(a, b);
            check_bitparallel(a, a);
            std::string ab, ba;
            for (size_t i = 0; i < len; i += 2) {
                ab += "ab";
                ba += "ba";
            }
            check_bitparallel(ab, ba);
            check_bitparallel(ab, std::string(ba.rbegin(), ba.rend()));
        }
    }
}

namespace {
template <typename Str>
void check_cached(const Str& s1, const Str& s2)
{
    using CharT = typename Str::value_type;
    size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
    rapidfuzz::CachedDamerauLevenshtein<CharT> scorer(s1);
    size_t maxlen = std::max(s1.size(), s2.size());
    INFO("len1 = " << s1.size() << ", len2 = " << s2.size());
    REQUIRE(scorer.distance(s2) == reference);
    REQUIRE(scorer.distance(s2.begin(), s2.end()) == reference);
    const size_t below = (reference > 0) ? reference - 1 : 0;
    for (size_t cutoff : {size_t(0), size_t(1), size_t(2), size_t(7), size_t(40), below, reference,
                          reference + 1, maxlen, maxlen + 5})
    {
        size_t expected = reference <= cutoff ? reference : cutoff + 1;
        REQUIRE(scorer.distance(s2, cutoff) == expected);
    }
    REQUIRE_THAT(scorer.normalized_similarity(s2),
                 WithinAbs(maxlen ? 1.0 - double(reference) / double(maxlen) : 1.0, 0.0001));
}
} // namespace

TEST_CASE("CachedDamerauLevenshtein")
{

    SECTION("empty strings")
    {
        check_cached(std::string(""), std::string(""));
        check_cached(std::string(""), std::string("abc"));
        check_cached(std::string("abc"), std::string(""));
    }

    SECTION("random strings of all size classes, with and without a common affix")
    {
        std::mt19937 engine(31337);
        for (int iter = 0; iter < 4000; ++iter) {
            size_t alphabet = 2 + engine() % 6;
            auto gen = [&](size_t len) {
                std::string str;
                for (size_t i = 0; i < len; ++i)
                    str += static_cast<char>('a' + engine() % alphabet);
                return str;
            };
            size_t len1 = engine() % 3 ? 1 + engine() % 70 : 1 + engine() % 400;
            std::string s1 = gen(len1);
            std::string s2;
            switch (engine() % 6) {
            case 0: s2 = gen(1 + engine() % 10); break;                      /* much shorter */
            case 1: s2 = gen(len1 * 4 + engine() % 50); break;               /* much longer */
            case 2: s2 = gen(len1); break;                                   /* unrelated */
            case 3: /* long common prefix and suffix, edit in the middle */
                s2 = s1;
                if (s2.size() > 4) std::swap(s2[s2.size() / 2], s2[s2.size() / 2 + 1]);
                break;
            case 4: /* only a short affix is shared */
                s2 = s1.substr(0, 1 + engine() % 3) + gen(len1) +
                     s1.substr(s1.size() - std::min<size_t>(2, s1.size()));
                break;
            default: s2 = random_edits(engine, s1, alphabet, 15); break;
            }
            check_cached(s1, s2);
        }
    }

    SECTION("wide characters")
    {
        std::mt19937 engine(99);
        for (int iter = 0; iter < 800; ++iter) {
            size_t alphabet = 2 + engine() % 6;
            size_t len = 1 + engine() % 250;
            std::u32string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char32_t>(1 + engine() % alphabet) * 70001u + 1000u;
            std::u32string s2 = random_edits(engine, s1, alphabet, 10);
            for (auto& ch : s2)
                if (ch < 1000u) ch = 1000u;
            check_cached(s1, s2);
        }
    }

    SECTION("a scorer is reusable and independent of earlier calls")
    {
        std::string s1(150, 'a');
        s1[3] = 'b';
        s1[100] = 'c';
        rapidfuzz::CachedDamerauLevenshtein<char> scorer(s1);
        std::mt19937 engine(5);
        for (int iter = 0; iter < 200; ++iter) {
            std::string s2 = random_edits(engine, s1, 3, 20);
            for (auto& ch : s2)
                ch = static_cast<char>('a' + (ch - 1) % 3);
            REQUIRE(scorer.distance(s2) == rapidfuzz_reference::damerau_levenshtein_distance(s1, s2));
        }
    }
}

#ifdef RAPIDFUZZ_SIMD
namespace {
template <int MaxLen, typename CharT>
void check_multi_damerau_levenshtein(std::mt19937& engine, size_t alphabet, size_t count)
{
    using Str = std::basic_string<CharT>;
    auto gen = [&](size_t len) {
        Str str;
        for (size_t i = 0; i < len; ++i)
            str += static_cast<CharT>(1 + engine() % alphabet);
        return str;
    };

    /* strings of different lengths (incl. empty strings and exactly MaxLen) in the different simd lanes */
    std::vector<Str> inputs;
    for (size_t i = 0; i < count; ++i) {
        size_t len = (i % 7 == 0) ? 0 : (i % 5 == 0) ? MaxLen : engine() % (MaxLen + 1);
        inputs.push_back(gen(len));
    }

    rapidfuzz::experimental::MultiDamerauLevenshteinShort<MaxLen> scorer(count);
    for (const auto& s1 : inputs)
        scorer.insert(s1);

    std::vector<size_t> results(scorer.result_count());
    for (int iter = 0; iter < 12; ++iter) {
        Str s2;
        switch (engine() % 4) {
        case 0: s2 = gen(engine() % (MaxLen * 3 + 1)); break;
        case 1: s2 = inputs[engine() % inputs.size()]; break;
        default:
            s2 = inputs[engine() % inputs.size()];
            for (size_t e = 0, n = engine() % 5; e < n && s2.size() > 1; ++e) {
                size_t pos = engine() % (s2.size() - 1);
                if (engine() % 2)
                    std::swap(s2[pos], s2[std::min(s2.size() - 1, pos + 1 + engine() % 5)]);
                else
                    s2[pos] = static_cast<CharT>(1 + engine() % alphabet);
            }
        }

        for (size_t cutoff : {std::numeric_limits<size_t>::max(), size_t(0), size_t(2), size_t(MaxLen / 2)}) {
            scorer.distance(results.data(), results.size(), s2, cutoff);
            for (size_t i = 0; i < inputs.size(); ++i) {
                size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(inputs[i], s2);
                size_t expected = reference <= cutoff ? reference : cutoff + 1;
                INFO("MaxLen = " << MaxLen << ", lane = " << i << ", len1 = " << inputs[i].size()
                                 << ", len2 = " << s2.size() << ", cutoff = " << cutoff);
                REQUIRE(results[i] == expected);
            }
        }
    }
}
} // namespace

TEST_CASE("MultiDamerauLevenshteinShort")
{
    std::mt19937 engine(2718);
    for (int iter = 0; iter < 40; ++iter) {
        size_t alphabet = 2 + engine() % 5;
        size_t count = 1 + engine() % 70;
        check_multi_damerau_levenshtein<8, char>(engine, alphabet, count);
        check_multi_damerau_levenshtein<16, char>(engine, alphabet, count);
        check_multi_damerau_levenshtein<32, char>(engine, alphabet, count);
        check_multi_damerau_levenshtein<64, char>(engine, alphabet, count);
        /* characters outside of the extended ascii range use the hashmap of the pattern match vector */
        check_multi_damerau_levenshtein<16, char32_t>(engine, alphabet + 300, count);
        check_multi_damerau_levenshtein<64, char32_t>(engine, alphabet + 300, count);
    }
}

namespace {
template <typename CharT>
void check_multi_damerau_levenshtein_long(std::mt19937& engine, size_t alphabet_base)
{
    using Str = std::basic_string<CharT>;
    /* lengths around the block boundaries, so transpositions and the band cross them */
    static const size_t lens[] = {0, 1, 2, 63, 64, 65, 66, 127, 128, 129, 200, 300, 500};
    const size_t nlens = sizeof(lens) / sizeof(lens[0]);

    size_t alphabet = 2 + engine() % 6;
    size_t count = 1 + engine() % 11;
    auto gen = [&](size_t len) {
        Str str;
        for (size_t i = 0; i < len; ++i)
            str += static_cast<CharT>(alphabet_base + engine() % alphabet);
        return str;
    };
    /* length preserving edits give equal length strings, so the band is as narrow as possible */
    const bool keep_len = engine() % 4 == 0;
    auto edit = [&](Str s, size_t edits) {
        for (size_t e = 0; e < edits && s.size() > 2; ++e) {
            size_t pos = engine() % (s.size() - 1);
            switch (keep_len ? 2 + engine() % 3 : engine() % 5) {
            case 0: s.erase(pos, 1); break;
            case 1: s.insert(pos, 1, static_cast<CharT>(alphabet_base + engine() % alphabet)); break;
            case 2: s[pos] = static_cast<CharT>(alphabet_base + engine() % alphabet); break;
            case 3: std::swap(s[pos], s[pos + 1]); break;
            default: std::swap(s[pos], s[std::min(s.size() - 1, pos + 2 + engine() % 70)]); break;
            }
        }
        return s;
    };

    bool similar = engine() % 3 != 0;
    Str base = gen(lens[engine() % nlens] + engine() % 3);
    std::vector<Str> inputs;
    size_t max_len = 0;
    for (size_t i = 0; i < count; ++i) {
        inputs.push_back(similar ? edit(base, engine() % 12) : gen(lens[engine() % nlens]));
        max_len = std::max(max_len, inputs.back().size());
    }

    rapidfuzz::experimental::MultiDamerauLevenshteinLong scorer(count, max_len);
    for (const auto& s1 : inputs)
        scorer.insert(s1);

    Str s2 = similar ? edit(base, engine() % 12) : gen(lens[engine() % nlens]);
    std::vector<size_t> results(scorer.result_count());
    std::vector<size_t> references;
    for (const auto& s1 : inputs)
        references.push_back(rapidfuzz_reference::damerau_levenshtein_distance(s1, s2));

    for (size_t cutoff : {std::numeric_limits<size_t>::max(), size_t(0), size_t(1), size_t(5), size_t(30),
                          size_t(engine() % 300), size_t(engine() % 100)})
    {
        scorer.distance(results.data(), results.size(), s2, cutoff);
        for (size_t i = 0; i < inputs.size(); ++i) {
            size_t expected = references[i] <= cutoff ? references[i] : cutoff + 1;
            INFO("lane = " << i << ", len1 = " << inputs[i].size() << ", len2 = " << s2.size()
                           << ", cutoff = " << cutoff << ", reference = " << references[i]);
            REQUIRE(results[i] == expected);
        }
    }
}
} // namespace

TEST_CASE("MultiDamerauLevenshteinLong")
{
    SECTION("single transposition with a narrow band")
    {
        for (size_t len : std::initializer_list<size_t>{66, 74, 130, 200}) {
            std::string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char>('c' + i % 20);
            for (size_t gap : std::initializer_list<size_t>{0, 1, 5, 70}) {
                for (size_t pos = 0; pos + gap + 2 <= len; pos += 7) {
                    std::string s2 = s1;
                    std::swap(s2[pos], s2[pos + gap + 1]);
                    /* alternatively transpose adjacent characters with insertions in between */
                    if (gap % 2 == 1) {
                        s2 = s1;
                        std::swap(s2[pos], s2[pos + 1]);
                        s2.insert(pos + 1, std::string(gap, 'x'));
                    }
                    rapidfuzz::experimental::MultiDamerauLevenshteinLong scorer(2, len);
                    scorer.insert(s1);
                    scorer.insert(s2);
                    size_t reference = rapidfuzz_reference::damerau_levenshtein_distance(s1, s2);
                    std::vector<size_t> results(scorer.result_count());
                    for (size_t cutoff : std::initializer_list<size_t>{0, 1, 2, reference, reference + 1}) {
                        scorer.distance(results.data(), results.size(), s2, cutoff);
                        INFO("len = " << len << ", pos = " << pos << ", gap = " << gap
                                      << ", cutoff = " << cutoff);
                        REQUIRE(results[0] == (reference <= cutoff ? reference : cutoff + 1));
                        REQUIRE(results[1] == 0);
                    }
                }
            }
        }
    }

    std::mt19937 engine(31415);
    for (int iter = 0; iter < 250; ++iter) {
        check_multi_damerau_levenshtein_long<char>(engine, 1);
        check_multi_damerau_levenshtein_long<uint16_t>(engine, 1);
        /* characters outside of the extended ascii range use the hashmap of the pattern match vector */
        check_multi_damerau_levenshtein_long<char32_t>(engine, 300);
    }
}
#endif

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
