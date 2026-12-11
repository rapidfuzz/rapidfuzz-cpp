#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <algorithm>
#include <random>
#include <rapidfuzz/details/types.hpp>
#include <rapidfuzz/distance/OSA.hpp>
#include <string>
#include <vector>

#include "../../rapidfuzz_reference/OSA.hpp"
#include "../common.hpp"

template <typename Sentence1, typename Sentence2>
size_t osa_distance(const Sentence1& s1, const Sentence2& s2, size_t max = std::numeric_limits<size_t>::max())
{
    size_t res1 = rapidfuzz::osa_distance(s1, s2, max);
    size_t res2 = rapidfuzz::osa_distance(s1.begin(), s1.end(), s2.begin(), s2.end(), max);
    size_t res3 = rapidfuzz::osa_distance(make_bidir(s1.begin()), make_bidir(s1.end()),
                                          make_bidir(s2.begin()), make_bidir(s2.end()), max);
    rapidfuzz::CachedOSA<rapidfuzz::char_type<Sentence1>> scorer(s1);
    size_t res4 = scorer.distance(s2, max);
    size_t res5 = scorer.distance(s2.begin(), s2.end(), max);
#ifdef RAPIDFUZZ_SIMD
    if (s1.size() <= 64) {
        std::vector<size_t> results(256 / 8);

        if (s1.size() <= 8) {
            rapidfuzz::experimental::MultiOSA<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiOSA<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiOSA<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiOSA<64> simd_scorer(1);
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

/* test some very simple cases of the osa distance */
TEST_CASE("osa[simple]")
{
    {
        std::string s1 = "";
        std::string s2 = "";
        REQUIRE(osa_distance(s1, s2) == 0);
    }

    {
        std::string s1 = "aaaa";
        std::string s2 = "";
        REQUIRE(osa_distance(s1, s2) == 4);
        REQUIRE(osa_distance(s2, s1) == 4);
        REQUIRE(osa_distance(s1, s2, 1) == 2);
        REQUIRE(osa_distance(s2, s1, 1) == 2);
    }

    {
        std::string s1 = "CA";
        std::string s2 = "ABC";
        REQUIRE(osa_distance(s1, s2) == 3);
    }

    {
        std::string s1 = "CA";
        std::string s2 = "AC";
        REQUIRE(osa_distance(s1, s2) == 1);
    }

    {
        std::string filler = str_multiply(std::string("a"), 64);
        std::string s1 = std::string("a") + filler + "CA" + filler + std::string("a");
        std::string s2 = std::string("b") + filler + "AC" + filler + std::string("b");
        REQUIRE(osa_distance(s1, s2) == 3);
    }
}

namespace {
template <typename S>
void check_osa_against_reference(const S& a, const S& b, size_t max)
{
    size_t dist = rapidfuzz_reference::osa_distance(a, b);
    size_t expected = dist <= max ? dist : max + 1;
    REQUIRE(osa_distance(a, b, max) == expected);
    REQUIRE(osa_distance(b, a, max) == expected);
}

template <typename S, typename Gen>
void osa_fuzz(Gen& gen, size_t iterations, size_t step)
{
    using C = typename S::value_type;
    for (size_t it = 0; it < iterations; ++it) {
        size_t alpha = 2 + gen() % 4;
        auto rand_char = [&]() { return static_cast<C>(size_t('a') + (gen() % alpha) * step); };
        S a(gen() % 300, C('a'));
        for (auto& c : a)
            c = rand_char();

        S b = a;
        if (gen() % 3 == 0) {
            b.assign(gen() % 300, C('a'));
            for (auto& c : b)
                c = rand_char();
        }
        else {
            size_t edits = gen() % (gen() % 2 ? 8 : 60);
            for (size_t k = 0; k < edits && !b.empty(); ++k) {
                size_t p = gen() % b.size();
                switch (gen() % 4) {
                case 0: b[p] = rand_char(); break;
                case 1: b.erase(p, 1); break;
                case 2: b.insert(p, 1, rand_char()); break;
                default:
                    if (p + 1 < b.size()) std::swap(b[p], b[p + 1]);
                }
            }
        }

        size_t max = gen() % 3 == 0 ? std::numeric_limits<size_t>::max() : gen() % 80;
        check_osa_against_reference(a, b, max);
    }
}
} // namespace

TEST_CASE("osa[fuzz against reference implementation]")
{
    std::mt19937 gen(42);
    osa_fuzz<std::string>(gen, 20000, 1);
    /* characters > 255 do not use the extended ascii lookup table */
    osa_fuzz<std::u32string>(gen, 10000, 300);
}

TEST_CASE("osa[score_cutoff at path boundaries]")
{
    std::mt19937 gen(7);
    /* s1 sizes around the single word / blockwise switch, cutoffs around 2 * max + 1 <= 64 */
    for (size_t len : {63u, 64u, 65u, 127u, 128u, 129u}) {
        for (size_t max : {0u, 1u, 2u, 30u, 31u, 32u, 33u, 64u}) {
            for (int rep = 0; rep < 20; ++rep) {
                std::string a(len, 'a');
                for (auto& c : a)
                    c = static_cast<char>('a' + gen() % 3);
                std::string b = a;
                for (size_t k = 0; k < max + 2 && !b.empty(); ++k) {
                    size_t p = gen() % b.size();
                    if (gen() % 2)
                        b[p] = static_cast<char>('a' + gen() % 3);
                    else if (p + 1 < b.size())
                        std::swap(b[p], b[p + 1]);
                }
                size_t dist = rapidfuzz_reference::osa_distance(a, b);
                check_osa_against_reference(a, b, max);
                /* cutoff equal to / just below the real distance */
                check_osa_against_reference(a, b, dist);
                if (dist > 0) check_osa_against_reference(a, b, dist - 1);
            }
        }
    }
}

TEST_CASE("osa[transposition across word boundary with score_cutoff]")
{
    for (size_t pos : {62u, 63u, 64u, 126u, 127u, 128u}) {
        std::string a(200, 'a');
        for (size_t i = 0; i < a.size(); ++i)
            a[i] = static_cast<char>('a' + i % 7);
        std::string b = a;
        std::swap(b[pos], b[pos + 1]);
        for (size_t max : {0u, 1u, 2u, 5u, 40u, 100u}) {
            /* the real distance is 1; with max == 0 the "exceeded" value max + 1 is also 1 */
            size_t expected = 1;
            REQUIRE(osa_distance(a, b, max) == expected);
            REQUIRE(osa_distance(b, a, max) == expected);
        }
    }
}

TEST_CASE("osa[length difference larger than score_cutoff]")
{
    std::string a(100, 'a');
    std::string b(200, 'a');
    REQUIRE(osa_distance(a, b, 99) == 100);
    REQUIRE(osa_distance(a, b, 100) == 100);
    REQUIRE(osa_distance(b, a, 10) == 11);
}
