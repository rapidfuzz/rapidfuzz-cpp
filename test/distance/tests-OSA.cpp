#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <algorithm>
#include <random>
#include <rapidfuzz/details/types.hpp>
#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/distance/OSA.hpp>
#include <string>
#include <vector>

#include "../../rapidfuzz_reference/OSA.hpp"
#include "../common.hpp"
#include "similar_strings.hpp"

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
            rapidfuzz::experimental::MultiOSAShort<8> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 16) {
            rapidfuzz::experimental::MultiOSAShort<16> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 32) {
            rapidfuzz::experimental::MultiOSAShort<32> simd_scorer(1);
            simd_scorer.insert(s1);
            simd_scorer.distance(&results[0], results.size(), s2, max);
            REQUIRE(res1 == results[0]);
        }
        if (s1.size() <= 64) {
            rapidfuzz::experimental::MultiOSAShort<64> simd_scorer(1);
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
    osa_fuzz<std::string>(gen, 2500, 1);
    /* characters > 255 do not use the extended ascii lookup table */
    osa_fuzz<std::u32string>(gen, 1250, 300);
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

namespace {
void check_osa_editops(const rapidfuzz::Editops& ops, const std::string& s1, const std::string& s2)
{
    INFO("s1 = " << s1 << ", s2 = " << s2);
    /* every operation (including a transposition) costs 1 */
    REQUIRE(ops.size() == rapidfuzz_reference::osa_distance(s1, s2));
    REQUIRE(ops.get_src_len() == s1.size());
    REQUIRE(ops.get_dest_len() == s2.size());
    REQUIRE(ops.apply<std::basic_string<char>>(s1, s2) == s2);

    for (size_t i = 0; i < ops.size(); ++i) {
        /* editops are sorted */
        if (i > 0) {
            REQUIRE(ops[i - 1].src_pos <= ops[i].src_pos);
            REQUIRE(ops[i - 1].dest_pos <= ops[i].dest_pos);
        }
        /* OSA only transposes adjacent characters */
        if (ops[i].type == rapidfuzz::EditType::Transpose) {
            REQUIRE(ops[i].src_pos2 == ops[i].src_pos + 1);
            REQUIRE(ops[i].dest_pos2 == ops[i].dest_pos + 1);
        }
    }

    rapidfuzz::Opcodes opcodes(ops);
    REQUIRE(opcodes.apply<std::basic_string<char>>(s1, s2) == s2);
    REQUIRE(rapidfuzz::Editops(opcodes) == ops);
    REQUIRE(ops.inverse().apply<std::basic_string<char>>(s2, s1) == s1);
}

/* alignment without hirschbergs algorithm */
rapidfuzz::Editops osa_editops_matrix(const std::string& s1, const std::string& s2)
{
    rapidfuzz::Editops ops;
    rapidfuzz::detail::osa_align(ops, rapidfuzz::detail::make_range(s1), rapidfuzz::detail::make_range(s2));
    ops.set_src_len(s1.size());
    ops.set_dest_len(s2.size());
    return ops;
}

/* the split of hirschbergs algorithm has to be consistent with the distance */
void check_osa_hirschberg_pos(const std::string& s1, const std::string& s2)
{
    if (s1.size() < 2 || s2.size() < 2) return;
    size_t dist = rapidfuzz_reference::osa_distance(s1, s2);
    for (size_t max : {std::numeric_limits<size_t>::max(), dist, dist + 17}) {
        INFO("s1 = " << s1 << ", s2 = " << s2 << ", max = " << max);
        auto hpos = rapidfuzz::detail::osa_find_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                               rapidfuzz::detail::make_range(s2), max);
        REQUIRE(hpos.left_score + hpos.right_score + (hpos.transpose ? 1 : 0) == dist);
        REQUIRE(hpos.left_s1 <= hpos.right_s1);
        REQUIRE(hpos.right_s1 <= s1.size());
        REQUIRE(hpos.right_s2 <= s2.size());
        REQUIRE(rapidfuzz_reference::osa_distance(s1.substr(0, hpos.left_s1), s2.substr(0, hpos.left_s2)) ==
                hpos.left_score);
        REQUIRE(rapidfuzz_reference::osa_distance(s1.substr(hpos.right_s1), s2.substr(hpos.right_s2)) ==
                hpos.right_score);
        if (hpos.transpose) {
            REQUIRE(hpos.right_s1 == hpos.left_s1 + 2);
            REQUIRE(hpos.right_s2 == hpos.left_s2 + 2);
            REQUIRE(s1[hpos.left_s1] == s2[hpos.left_s2 + 1]);
            REQUIRE(s1[hpos.left_s1 + 1] == s2[hpos.left_s2]);
        }
    }
}

void check_osa_editops_all(const std::string& s1, const std::string& s2)
{
    size_t dist = rapidfuzz_reference::osa_distance(s1, s2);
    check_osa_editops(rapidfuzz::osa_editops(s1, s2), s1, s2);
    check_osa_editops(rapidfuzz::osa_editops(s1.begin(), s1.end(), s2.begin(), s2.end()), s1, s2);
    check_osa_editops(rapidfuzz::osa_editops(s1, s2, dist), s1, s2);
    check_osa_editops(rapidfuzz::osa_editops(s1, s2, 0), s1, s2);
    check_osa_editops(osa_editops_matrix(s1, s2), s1, s2);
    check_osa_hirschberg_pos(s1, s2);
}

std::string random_string(std::mt19937& engine, size_t len, size_t alphabet)
{
    std::string str;
    for (size_t i = 0; i < len; ++i)
        str += static_cast<char>('a' + engine() % alphabet);
    return str;
}

std::string random_edits(std::mt19937& engine, std::string s, size_t edits, size_t alphabet)
{
    for (size_t e = 0; e < edits && s.size() > 2; ++e) {
        size_t pos = engine() % (s.size() - 1);
        switch (engine() % 5) {
        case 0:
        case 1: std::swap(s[pos], s[pos + 1]); break;
        case 2: s.erase(pos, 1); break;
        case 3: s.insert(pos, 1, static_cast<char>('a' + engine() % alphabet)); break;
        default: s[pos] = static_cast<char>('a' + engine() % alphabet);
        }
    }
    return s;
}
} // namespace

TEST_CASE("osa editops")
{
    SECTION("examples")
    {
        check_osa_editops_all("", "");
        check_osa_editops_all("a", "");
        check_osa_editops_all("", "ab");
        check_osa_editops_all("ab", "ba");
        check_osa_editops_all("abc", "bac");
        check_osa_editops_all("CA", "ABC");
        check_osa_editops_all("a cat", "an abct");
        check_osa_editops_all("abcd", "badc");
    }

    SECTION("transposition is returned")
    {
        auto ops = rapidfuzz::osa_editops(std::string("abcd"), std::string("acbd"));
        REQUIRE(ops.size() == 1);
        REQUIRE(ops[0].type == rapidfuzz::EditType::Transpose);
        REQUIRE(ops[0].src_pos == 1);
        REQUIRE(ops[0].src_pos2 == 2);
    }

    /* OSA does not allow editing a transposed substring again ("CA" -> "ABC" costs 3 instead of 2) */
    SECTION("no edits inside of transposition")
    {
        REQUIRE(rapidfuzz::osa_editops(std::string("CA"), std::string("ABC")).size() == 3);
    }

    SECTION("random strings")
    {
        std::mt19937 engine(12345);
        for (int iter = 0; iter < 10000; ++iter) {
            size_t alphabet = 2 + engine() % 4;
            check_osa_editops_all(random_string(engine, engine() % 14, alphabet),
                                  random_string(engine, engine() % 14, alphabet));
        }
    }

    SECTION("similar strings")
    {
        std::mt19937 engine(54321);
        for (int iter = 0; iter < 3000; ++iter) {
            size_t alphabet = 2 + engine() % 4;
            std::string s1 = random_string(engine, 2 + engine() % 80, alphabet);
            check_osa_editops_all(s1, random_edits(engine, s1, 1 + engine() % 6, alphabet));
        }
    }

    /* more than 64 characters use the blockwise implementation */
    SECTION("long strings")
    {
        std::mt19937 engine(777);
        for (int iter = 0; iter < 150; ++iter) {
            size_t alphabet = 2 + engine() % 6;
            std::string s1 = random_string(engine, 60 + engine() % 400, alphabet);
            std::string s2 = (engine() % 8 == 0) ? random_string(engine, 60 + engine() % 400, alphabet)
                                                 : random_edits(engine, s1, 1 + engine() % 60, alphabet);
            check_osa_editops_all(s1, s2);
            check_osa_editops_all(s2, s1);
        }
    }

    /* hirschbergs algorithm is only used when the matrix gets large (> 1 MiB), so this needs long strings.
     * Transpositions are placed around the middle of s2, where the alignment is split. */
    SECTION("very long strings")
    {
        std::mt19937 engine(4242);
        for (size_t len : {2500u}) {
            std::string s1 = random_string(engine, len, 4);
            std::string s2 = random_edits(engine, s1, len / 50, 4);
            check_osa_editops(rapidfuzz::osa_editops(s1, s2), s1, s2);

            for (size_t offset = 0; offset < 6; ++offset) {
                std::string s3 = s1;
                size_t pos = len / 2 - 3 + offset;
                std::swap(s3[pos], s3[pos + 1]);
                check_osa_editops(rapidfuzz::osa_editops(s1, s3), s1, s3);
                check_osa_editops(rapidfuzz::osa_editops(s3, s1), s3, s1);
            }
        }
    }

    SECTION("transposition on the split position")
    {
        for (size_t len : {4u, 10u, 11u, 70u, 130u, 131u}) {
            std::string s1;
            for (size_t i = 0; i < len; ++i)
                s1 += static_cast<char>('a' + i % 23);
            for (size_t pos = 0; pos + 1 < len; ++pos) {
                std::string s2 = s1;
                std::swap(s2[pos], s2[pos + 1]);
                check_osa_editops_all(s1, s2);
            }
        }
    }
}

TEST_CASE("osa editops[score_hint with a tiny string]")
{
    /* A score_hint much smaller than the distance is only a guess, which has to be corrected. This must work
     * when one of the strings is too short for Hirschbergs algorithm, e.g. when s1 is empty. */
    auto check = [](const std::string& s1, const std::string& s2) {
        size_t dist = rapidfuzz_reference::osa_distance(s1, s2);
        for (size_t score_hint : {size_t(0), size_t(31), size_t(64), dist ? dist - 1 : 0, dist})
            check_osa_editops(rapidfuzz::osa_editops(s1, s2, score_hint), s1, s2);
    };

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

#ifdef RAPIDFUZZ_SIMD
/* swaps adjacent characters, so the OSA distance is smaller than the Levenshtein distance */
template <typename CharT>
static std::vector<CharT> swap_neighbours(std::vector<CharT> s, size_t swaps, std::mt19937_64& gen)
{
    for (size_t i = 0; i < swaps && s.size() > 1; ++i) {
        size_t pos = gen() % (s.size() - 1);
        std::swap(s[pos], s[pos + 1]);
    }
    return s;
}

template <typename CharT>
static void check_multi_osa_long(std::mt19937_64& gen)
{
    /* lengths around the block boundaries, so transpositions cross them */
    static const size_t lens[] = {0, 1, 2, 63, 64, 65, 66, 127, 128, 129, 200, 300, 500};

    for (int iter = 0; iter < 200; ++iter) {
        size_t alphabet = 1 + gen() % 6;
        size_t count = 1 + gen() % 11;
        size_t base_len = lens[gen() % (sizeof(lens) / sizeof(lens[0]))] + gen() % 3;
        bool similar = iter % 3 != 0;

        std::vector<std::vector<CharT>> strings;
        auto base = random_string<CharT>(base_len, alphabet, gen);
        for (size_t i = 0; i < count; ++i) {
            auto str =
                similar ? swap_neighbours(mutate_string(base, gen() % 8, alphabet, gen), gen() % 40, gen)
                        : random_string<CharT>(lens[gen() % (sizeof(lens) / sizeof(lens[0]))], alphabet, gen);
            strings.push_back(std::move(str));
        }

        rapidfuzz::experimental::MultiOSALong scorer(count);
        for (const auto& str : strings)
            scorer.insert(str);

        auto s2 = similar
                      ? swap_neighbours(mutate_string(base, gen() % 8, alphabet, gen), gen() % 40, gen)
                      : random_string<CharT>(lens[gen() % (sizeof(lens) / sizeof(lens[0]))], alphabet, gen);
        std::vector<size_t> results(scorer.result_count());

        for (size_t cutoff : {std::numeric_limits<size_t>::max(), size_t(0), size_t(5), size_t(30),
                              size_t(gen() % 300), size_t(gen() % 100)})
        {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < count; ++i)
                REQUIRE(results[i] == rapidfuzz::osa_distance(strings[i], s2, cutoff));
        }
    }
}

TEST_CASE("MultiOSALong")
{
    std::mt19937_64 gen(42);
    SECTION("char")
    {
        check_multi_osa_long<char>(gen);
    }
    SECTION("uint16_t")
    {
        check_multi_osa_long<uint16_t>(gen);
    }
    SECTION("uint32_t")
    {
        check_multi_osa_long<uint32_t>(gen);
    }
}

TEST_CASE("MultiOSALong[transposition on the edge of the band]")
{
    /* a score_cutoff equal to the distance places the transposition on the outermost diagonal of the band */
    auto check = [](const std::string& s1, const std::string& s2) {
        size_t dist = rapidfuzz_reference::osa_distance(s1, s2);
        rapidfuzz::experimental::MultiOSALong scorer(1);
        scorer.insert(s1);
        std::vector<size_t> results(scorer.result_count());

        for (size_t cutoff : {dist - 1, dist, dist + 1}) {
            scorer.distance(&results[0], results.size(), s2, cutoff);
            REQUIRE(results[0] == std::min(dist, cutoff + 1));
        }
    };

    /* slides the transposition across the 64 character block boundaries */
    for (size_t len = 40; len < 135; ++len) {
        std::string a(len, 'a');
        std::string b(16, 'b');
        check(a + "xyz", a + "yxz" + b + b);
        check(a + "xyz" + b + b, a + "yxz");
        check(b + a + "xyz", a + "yxz" + b);
        check(a + "xyz" + b, b + a + "yxz");
        check(b + b + a + "xyz", a + "yxz");
        check(a + "xyz", b + b + a + "yxz");
    }
}
#endif
