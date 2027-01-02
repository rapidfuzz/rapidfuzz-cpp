#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers_floating_point.hpp>
#endif

#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/fuzz.hpp>

#include <cmath>
#include <functional>
#include <memory>
#include <random>

#include "common.hpp"

namespace fuzz = rapidfuzz::fuzz;

using MetricPtr = double (*)(const std::string&, const std::string&, double);
struct Metric {
    MetricPtr call;
    const char* name;
    bool symmetric;
};

#define LIST_OF_METRICS(FUNC)                                                                                \
    /*   func                          symmetric */                                                          \
    FUNC(fuzz::ratio, true)                                                                                  \
    FUNC(fuzz::partial_ratio, false)                                                                         \
    FUNC(fuzz::token_set_ratio, true)                                                                        \
    FUNC(fuzz::token_sort_ratio, true)                                                                       \
    FUNC(fuzz::token_ratio, true)                                                                            \
    FUNC(fuzz::partial_token_set_ratio, false)                                                               \
    FUNC(fuzz::partial_token_sort_ratio, false)                                                              \
    FUNC(fuzz::partial_token_ratio, false)                                                                   \
    FUNC(fuzz::WRatio, false)                                                                                \
    FUNC(fuzz::QRatio, true)

#define CREATE_METRIC(func, symmetric)                                                                       \
    Metric{[](const std::string& s1, const std::string& s2, double score_cutoff) {                           \
               return func(s1, s2, score_cutoff);                                                            \
           },                                                                                                \
           #func, symmetric},

std::vector<Metric> metrics = {LIST_OF_METRICS(CREATE_METRIC)};

void score_test(double expected, double input)
{
    REQUIRE(input <= 100);
    REQUIRE(input >= 0);
    REQUIRE_THAT(input, Catch::Matchers::WithinAbs(expected, 0.000001));
}

TEST_CASE("ratio at an exact percentage cutoff")
{
    std::string query, choice;
    SECTION("cutoff rounds up when normalized")
    {
        query = "voice";
        choice = "voices!";
    }
    SECTION("next higher cutoff rounds down when normalized")
    {
        query = "cat";
        choice = "category";
    }
    const double score = fuzz::ratio(query, choice);
    REQUIRE(score > 0.0);
    REQUIRE(score < 100.0);
    const double above = std::nextafter(score, 100.0);

    CHECK(fuzz::ratio(query, choice, score) == score);
    CHECK(fuzz::ratio(query, choice, above) == 0.0);

    fuzz::CachedRatio<char> cached(query);
    CHECK(cached.similarity(choice, score) == score);
    CHECK(cached.similarity(choice, above) == 0.0);

#ifdef RAPIDFUZZ_SIMD
    fuzz::experimental::MultiRatioShort<8> multi(1);
    multi.insert(query);
    std::vector<double> scores(multi.result_count());
    multi.similarity(scores.data(), scores.size(), choice, score);
    CHECK(scores[0] == score);
    multi.similarity(scores.data(), scores.size(), choice, above);
    CHECK(scores[0] == 0.0);
#endif
}

TEST_CASE("scorers at an exact percentage cutoff")
{
    std::mt19937 gen(42);
    const std::string alphabet = "abc ";
    auto random_string = [&](size_t max_len) {
        std::string res(1 + gen() % max_len, ' ');
        for (auto& ch : res)
            ch = alphabet[gen() % alphabet.size()];
        return res;
    };

    auto check = [](const std::string& name, double score, const std::function<double(double)>& scorer) {
        if (score <= 0.0 || score >= 100.0) return;
        INFO(name);
        CHECK(scorer(score) == score);
        CHECK(scorer(std::nextafter(score, 100.0)) == 0.0);
    };

    for (int i = 0; i < 2000; ++i) {
        std::string a = random_string(14);
        std::string b = random_string(30);
        check("ratio", fuzz::ratio(a, b), [&](double c) { return fuzz::ratio(a, b, c); });
        check("partial_ratio", fuzz::partial_ratio(a, b),
              [&](double c) { return fuzz::partial_ratio(a, b, c); });
        check("token_sort_ratio", fuzz::token_sort_ratio(a, b),
              [&](double c) { return fuzz::token_sort_ratio(a, b, c); });
        check("token_set_ratio", fuzz::token_set_ratio(a, b),
              [&](double c) { return fuzz::token_set_ratio(a, b, c); });
        check("partial_token_sort_ratio", fuzz::partial_token_sort_ratio(a, b),
              [&](double c) { return fuzz::partial_token_sort_ratio(a, b, c); });
        check("partial_token_set_ratio", fuzz::partial_token_set_ratio(a, b),
              [&](double c) { return fuzz::partial_token_set_ratio(a, b, c); });
        check("token_ratio", fuzz::token_ratio(a, b), [&](double c) { return fuzz::token_ratio(a, b, c); });
        check("partial_token_ratio", fuzz::partial_token_ratio(a, b),
              [&](double c) { return fuzz::partial_token_ratio(a, b, c); });
        check("WRatio", fuzz::WRatio(a, b), [&](double c) { return fuzz::WRatio(a, b, c); });
        check("QRatio", fuzz::QRatio(a, b), [&](double c) { return fuzz::QRatio(a, b, c); });
    }
}

/**
 * @name RatioTest
 *
 * @todo Enable 'testPartialTokenSortRatio' once the function is implemented
 */
TEST_CASE("RatioTest")
{
    const std::string s1 = "new york mets";
    const std::string s2 = "new YORK mets";
    const std::string s3 = "the wonderful new york mets";
    const std::string s4 = "new york mets vs atlanta braves";
    const std::string s5 = "atlanta braves vs new york mets";
    const std::string s6 = "new york mets - atlanta braves";
    const std::string s7 = "new york city mets - atlanta braves";
    // test silly corner cases
    const std::string s8 = "{";
    const std::string s9 = "{a";
    const std::string s10 = "a{";
    const std::string s10a = "{b";

    SECTION("testEqual")
    {
        score_test(100, fuzz::ratio(s1, s1));
        score_test(100, fuzz::ratio("test", "test"));
        score_test(100, fuzz::ratio(s8, s8));
        score_test(100, fuzz::ratio(s9, s9));
    }

    SECTION("testPartialRatio")
    {
        score_test(100, fuzz::partial_ratio(s1, s1));
        score_test(65, fuzz::ratio(s1, s3));
        score_test(100, fuzz::partial_ratio(s1, s3));
    }

    SECTION("testTokenSortRatio")
    {
        score_test(100, fuzz::token_sort_ratio(s1, s1));
        score_test(100, fuzz::token_sort_ratio("metss new york hello", "metss new york hello"));
    }

    SECTION("testTokenSetRatio")
    {
        score_test(100, fuzz::token_set_ratio(s4, s5));
        score_test(100, fuzz::token_set_ratio(s8, s8));
        score_test(100, fuzz::token_set_ratio(s9, s9));
        score_test(50, fuzz::token_set_ratio(s10, s10a));
    }

    SECTION("testPartialTokenSetRatio")
    {
        score_test(100, fuzz::partial_token_set_ratio(s4, s7));
    }

    SECTION("testWRatioEqual")
    {
        score_test(100, fuzz::WRatio(s1, s1));
    }

    SECTION("testWRatioPartialMatch")
    {
        // a partial match is scaled by .9
        score_test(90, fuzz::WRatio(s1, s3));
    }

    SECTION("testWRatioMisorderedMatch")
    {
        // misordered full matches are scaled by .95
        score_test(95, fuzz::WRatio(s4, s5));
    }

    SECTION("testIssue452") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/452 */
    {
        std::string b = "hello";
        b += str_multiply(std::string("abcde"), 7);
        score_test(90, fuzz::WRatio("hello", b));
    }

    SECTION("testTwoEmptyStrings")
    {
        score_test(100, fuzz::ratio("", ""));
        score_test(100, fuzz::partial_ratio("", ""));
        score_test(100, fuzz::token_sort_ratio("", ""));
        score_test(0, fuzz::token_set_ratio("", ""));
        score_test(100, fuzz::partial_token_sort_ratio("", ""));
        score_test(0, fuzz::partial_token_set_ratio("", ""));
        score_test(100, fuzz::token_ratio("", ""));
        score_test(100, fuzz::partial_token_ratio("", ""));
        score_test(0, fuzz::WRatio("", ""));
        score_test(0, fuzz::QRatio("", ""));
    }

    SECTION("testFirstStringEmpty")
    {
        for (auto& metric : metrics) {
            INFO("Score not 0 for " << metric.name);
            score_test(0, metric.call("test", "", 0));
        }
    }

    SECTION("testSecondStringEmpty")
    {
        for (auto& metric : metrics) {
            INFO("Score not 0 for " << metric.name);
            score_test(0, metric.call("", "test", 0));
        }
    }

    SECTION("testPartialRatioShortNeedle")
    {
        score_test(33.3333333, fuzz::partial_ratio("001", "220222"));
        score_test(100, fuzz::partial_ratio("physics 2 vid", "study physics physics 2 video"));
    }

    SECTION("testIssue206") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/206 */
    {
        const std::string str1 = "South Korea";
        const std::string str2 = "North Korea";

        for (auto& metric : metrics) {
            double score = metric.call(str1, str2, 0);
            INFO("score_cutoff does not work correctly for " << metric.name);
            score_test(0, metric.call(str1, str2, score + 0.0001));
            score_test(score, metric.call(str1, str2, score - 0.0001));
        }
    }

    SECTION("testIssue210") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/210 */
    {
        const std::string str1 = "bc";
        const std::string str2 = "bca";

        for (auto& metric : metrics) {
            double score = metric.call(str1, str2, 0);
            INFO("score_cutoff does not work correctly for " << metric.name);
            score_test(0, metric.call(str1, str2, score + 0.0001));
            score_test(score, metric.call(str1, str2, score - 0.0001));
        }
    }

    SECTION("testIssue231") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/231 */
    {
        const std::string str1 =
            "er merkantilismus f/rderte handel und verkehr mit teils marktkonformen, teils "
            "dirigistischen ma_nahmen.";
        const std::string str2 =
            "ils marktkonformen, teils dirigistischen ma_nahmen. an der schwelle zum 19. "
            "jahrhundert entstand ein neu";

        auto alignment = fuzz::partial_ratio_alignment(str1, str2);
        score_test(66.2337662, alignment.score);
        REQUIRE(alignment.src_start == 0);
        REQUIRE(alignment.src_end == 103);
        REQUIRE(alignment.dest_start == 0);
        REQUIRE(alignment.dest_end == 51);
    }

    SECTION("testIssue257") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/257 */
    {
        const std::string str1 = "aaaaaaaaaaaaaaaaaaaaaaaabacaaaaaaaabaaabaaaaaaaababbbbbbbbbbabbcb";
        const std::string str2 = "aaaaaaaaaaaaaaaaaaaaaaaababaaaaaaaabaaabaaaaaaaababbbbbbbbbbabbcb";

        score_test(98.4615385, fuzz::partial_ratio(str1, str2));
        score_test(98.4615385, fuzz::partial_ratio(str2, str1));
    }

    SECTION("testIssue257") /* test for https://github.com/rapidfuzz/RapidFuzz/issues/219 */
    {
        const std::string str1 =
            "TTAGCGCTACCGGTCGCCACCATGGTTTTCTAAGGGGAGGCCGTCATCAAAAGAGTTCATGTAGCACGAAGTCCACCTTTGAAGGATCGATGAATG"
            "GCCATGAATTCGAAATCGAGGGGAGGGCGAGAGAGGGCCGGCCTTACGAGGGCACACCCAAACTGCCAAACTGAAAGTGACCAAAGGCGGCCCGTT"
            "ACCATTCTCCTGGGACATACTGTAAGTGCATGGCACCACGCTCTATTTCTTAAAAAAAGTGTAGGGTCTGGCGCCCTCGGGGGCGGCTTAGGAAAA"
            "GAGGCCTGACCAATTTTTGTCTCTTATAGGTCACCACAGTTCATGTACGGAAGCAGAGCGTTCACGAAGCACCCAGCTGACATCCCGGACTACTAT"
            "GACAGAGCTTCCCGGAAGGACTCAAGTGGGAGCGGGTCATGAACTTCGAGGACGGTGGGGCAGTGACTGTGACACAGGACACCAGCCTGAAGATGG"
            "AACTCTTATCTACAAAGTAAAGCTAAGAGGAACCAACTTCCCGCCAGATGGGCCCGTTATGCAAAAGAAAACGATGGGGTGGGAAGCTTCTGCAGA"
            "GCGCCTTTACCCCGAGGATGGCGTCCTTAAGGGGGATATCAAAATGGCGCTACGCCTTAAGGATGGAGGCAGATATTTGGCAGACTTCAAAACAAC"
            "ATTACAAGGCGAAGAAGCCAGTCCAGATGCCTGGAGCTTGCAATGGTAAGCACCTCTGCCTGCCCCGCTAGTTGGGTGTGAGTGGCCCAGGCAGCC"
            "GCCTGCATTTAGCTCTAGCCGGGGTACGGGTGCCCCTTGATGCCTGAGGCCTCTCCTGTGGCTGAGGCGACTGGCCCAGAGTCTGGGTCTCCTCGA"
            "GGGTGGCCATCTGGCGTCACCTGTCATCTGCCACCTCTGACCCCTGCCTCTCTCCTCACAGTTGACCGGAAGCTCGACATAACGAGTCACAACGAG"
            "GACTACACAGTTGTCGAGCAGTACGAACGTTCCGAGGGTCGACACTCAACTGGCAGGATGGATGAGCTTTTACAAAGGGCGGGGGCGGAGGAAGCG"
            "GAGGAGGAGGAAGTGGTGGAGGAGGCTCGAAAGGTAAGTATCAGGGTTGCAGCGTTTCTCTGACCTCATATTCCAATGGATGTGTGAGAAGCATAG"
            "TGAGATCCGTTTACCCCTTTTGCTCAATTCTCACGTGGCTGTAGTCGTGTTTATAAGTCTGATCGTAATGGCAGCTTGGTCTGCGTGCCTTGAAAT"
            "TGTGGCCCCCACATGCATAATAAACGATCCTCTAGCACTACTTTCTGTCGAGCCACCTCAGCGCCCGTACAGTAATGTCTACAGCGCGTCTAACCC"
            "GACAAATGCGTTTCTTTCTCTCCTAGAACGAAAGATTACGGATCACAGAAACGTCTCGGAAAGTCCAAATAGAAAGAACGAGAAAGAAGAAAGTGA"
            "AGGATCACAAGAGCAACTCGAAAGAAAGAGACATAAGAAGGAACTCAGAAAAGGATGACAAGTATAAAAACAAAGTGAAGAAAAGAGCGAAGAGCA"
            "GAGTAGAAGCAAGAGTAAAGAGAAGAAGAGCAAATCGAAGGAAAGGTAAGTGGCTTTCAAGAACATTGGTAAAACGTCATGTGTATTGCGGTTCCA"
            "TGCTTACACAAATTCGTTCGCTTGTTTTCAGGGACTCGAAACACAACAGAAACGAAGAGAAGAGAATGAGAAGCAGAAGCAAAGGAAGAGACCATG"
            "AAAATGTCAAGGAAAAAGAAAAAACAGTCCGATAGCAAAGGCAAAGACCAGGAGCGGTCTCGGTCGAAGGAAAAATCTAAACAACTTGAATCAAAA"
            "TCTAACGAGCATGGTAAGTTCGCGAGACACTAAGTTGATTCTTAGTGTTTAGACGTGAAACTCCCTTGGAAGGTTTAACGAATACTGTTAATATTT"
            "TCAGATCACTCAAAATCCAAAAGAACCGACGGGCACAATCCCGGAGCCGTGAATGTGATATAACCAAGGAAGCACAGTTGCAATTCGAGAACAAGA"
            "GAAAGAAGCAGAAGTAGAGAGATCGCTCGAGAAGAGTGAGAAGCAGAACACATGATAGAGACAGAAGCCGGTCGAAAGAATACCACCGCTACAGAG"
            "AACAAGGTAAGCATGACTACTTGAGTGTAAATACGTTGTGATAGAGATGAAAAACAAAACCGAACATTACTTTGGGTAATAATTAACTTTTTTTTA"
            "ATAGAATATCGGGAGAAAGGAAGGTCGAGAAGCAGAGAAAGAAGGACGCCTCAGGAAGAAGCCGTTCGAAAGACAGAAGGAGAAGGAGAAGAGATT"
            "CGAAAGTTCAGAGCGTGAAGAGTCTCAATCGCGTAATAAAGACAAGTACGGGAACCAAGAAAGTAAAAGTTCCCACAGGAAGAACTCTGAAGAGCG"
            "AGAAAAGTAAAAAAGGGTTTCCTGTTTTTTGCCTATTTTGGGTAAAGGGGTTGATGGAGAAACAGGTGTGTGGACTGCTGAGGAGTGAGTTAGAAT"
            "AAATGGTGGTATCACTTCTTCAATGCTACTACAATGGAACAACAGTCGTTACCTGTTTTAAGTTCGTGGCGTCTTATGCTCCGGACAGGGACAGAT"
            "AGGCGGTTGACAGAGAGTTAAGATCTAGTACACTGGGTTTCCTAAATGTAAGAATTGGCCCGAATCCGGCCTAATATGCGAACTTTGTGCTACCAA"
            "GCGAGCGGGAAGCTAAGGGTGGGGAATTGCGGGTTTAATGGACCATCTCATGAGTCTAGCAGTTAATGTATCCTATCTTCCAAACAGGAATGTATT"
            "CGAAAGAGTAGAGACCATAATTCGTCTAACAACTCAAGGAAAAGAAGGCGGAGTAGAGCCGATTCCGAACCCTTTGCTAGGACTAGATAGCACGTG"
            "AACCTAGACTGTCTCTGAGACTGCGCCATTACGTCTCGATCAGTAACGATTGCATCGCGAGGCTGTGGATGTAAAACCTCTGCTGACCTTGACTGA"
            "CTGAGATACAATGCCTTCAGCAATGCGTGGCAG";
        const std::string str2 =
            "GTAAGGGTTTCCTGTTTTTTGCCTATTTTGGGTAAAGGGGGGTTGATGGAGAAACAGGTGTGTGGACTGCTGAGGAGTGAGTTAGAATAAATGGTG"
            "GTATCACTTCTTCAATGCTACAATGGAACAACAGTCGTTACCTGTTTTAAGTTCGTGGCGTCTTATGCTCCGGACAGGGACAGATAGGCGGTTAGA"
            "CAGAGAGTTAAGATCTAGTACACTGGGTTTCCTAAATGTAAAAATTGGCCCGAATCCGGCCTAATATGCGAACTTTGTGCTACCAAGCGAGCGGGA"
            "AGCTAAGGGTGGGGAGTGCGGGTTTAATGGACCATCTCGCAGGTCTAGCAGTTAATGTATCCTATCTTCCAAACAG";

        score_test(97.5274725, fuzz::partial_ratio(str1, str2));
        score_test(97.5274725, fuzz::partial_ratio(str2, str1));
        score_test(97.5274725, fuzz::partial_ratio(str1, str2, 97.5));
        score_test(97.5274725, fuzz::partial_ratio(str2, str1, 97.5));
    }
}

/* Seaweed (semi-local LCS) used by partial_ratio. The tests are layered, so a failure points at the broken
 * part: comb variants -> LCS tables -> partial_ratio search -> public partial_ratio */

namespace {
namespace rd = rapidfuzz::detail;
namespace fd = rapidfuzz::fuzz::fuzz_detail;
using Strand16 = rd::SeaweedStrand16;
using Strand32 = rd::SeaweedStrand32;

template <typename T = char>
std::vector<T> random_vec(std::mt19937& gen, size_t len, size_t alphabet)
{
    std::vector<T> v(len);
    for (auto& ch : v)
        ch = static_cast<T>('a' + gen() % alphabet);
    return v;
}

std::string random_text(std::mt19937& gen, size_t len, size_t alphabet)
{
    auto v = random_vec(gen, len, alphabet);
    return std::string(v.begin(), v.end());
}

/* ---- 1. comb ---------------------------------------------------------------------------------------- */

/* reference: combing row by row */
template <typename T>
void seaweed_comb_rows(const std::vector<T>& s1, const std::vector<T>& s2, std::vector<T>& h,
                       std::vector<T>& v)
{
    size_t len1 = s1.size(), len2 = s2.size();
    h.resize(len1);
    v.resize(len2);
    for (size_t i = 0; i < len1; ++i)
        h[i] = static_cast<T>(i);
    for (size_t j = 0; j < len2; ++j)
        v[j] = static_cast<T>(len1 + j);
    for (size_t i = 0; i < len1; ++i) {
        T hs = h[len1 - 1 - i];
        for (size_t j = 0; j < len2; ++j) {
            T vs = v[j];
            bool swap_strands = (s1[i] == s2[j]) || (hs > vs);
            v[j] = swap_strands ? hs : vs;
            hs = swap_strands ? vs : hs;
        }
        h[len1 - 1 - i] = hs;
    }
}

/* Runs a comb variant (returns false if it does not support the grid) on random text and compares it with
 * the reference. The arrays are padded as the contract of the comb demands, with characters from the
 * alphabet, so that the lanes beyond a diagonal can match. */
template <typename T, typename Comb>
bool check_comb(Comb comb, std::mt19937& gen, size_t len1, size_t len2)
{
    constexpr size_t pad = rd::SeaweedTraits<T>::padding();
    constexpr size_t s2_pad = rd::SeaweedTraits<T>::s2_padding();
    const size_t alphabet = 1 + gen() % 4;
    auto noise = [&](size_t n) { return random_vec<T>(gen, n, alphabet); };

    std::vector<T> s1 = noise(len1), s2 = noise(len2);
    std::vector<T> s1_rev(s1.rbegin(), s1.rend());
    for (T ch : noise(pad))
        s1_rev.push_back(ch);
    std::vector<T> s2_padded = noise(s2_pad);
    s2_padded.insert(s2_padded.end(), s2.begin(), s2.end());
    for (T ch : noise(s2_pad))
        s2_padded.push_back(ch);

    std::vector<T> h(len1 + pad, static_cast<T>(7)), v(len2 + pad, static_cast<T>(9)), ref_h, ref_v;
    if (!comb(s1_rev.data(), s2_padded.data() + s2_pad, len1, len2, h.data(), v.data())) return false;

    seaweed_comb_rows(s1, s2, ref_h, ref_v);
    INFO("len1 = " << len1 << ", len2 = " << len2 << ", alphabet = " << alphabet);
    REQUIRE(std::equal(ref_h.begin(), ref_h.end(), h.begin()));
    REQUIRE(std::equal(ref_v.begin(), ref_v.end(), v.begin()));
    /* the padding of h is not touched (the padding of v is scratch space) */
    for (size_t i = 0; i < pad; ++i)
        REQUIRE(h[len1 + i] == static_cast<T>(7));
    return true;
}

/* Checks a variant on sizes around the points where it changes behaviour (whole vectors of rows, the last
 * partial vector, grids barely longer than high) and on random sizes. It has to support exactly the grids
 * with len1 <= max_rows. */
template <typename T, typename Comb>
void check_comb_variant(Comb comb, size_t max_rows, uint32_t seed)
{
    std::mt19937 gen(seed);
    auto check = [&](size_t len1, size_t len2) {
        REQUIRE(check_comb<T>(comb, gen, len1, len2) == (len1 <= max_rows));
    };

    const size_t lanes = rd::SeaweedTraits<T>::lanes() ? rd::SeaweedTraits<T>::lanes() : 16;
    for (size_t len1 : {size_t(1), size_t(2), size_t(3), lanes - 1, lanes, lanes + 1, 2 * lanes + 1,
                        3 * lanes, 4 * lanes - 1, 4 * lanes, 4 * lanes + 1, 5 * lanes + 3})
    {
        for (size_t extra : {size_t(0), size_t(1), lanes - 1, lanes, lanes + 1, 3 * len1 + 5})
            check(len1, len1 + extra);
    }
    for (int it = 0; it < 200; ++it) {
        size_t len1 = 1 + gen() % 80;
        check(len1, len1 + gen() % 200);
    }
}

template <typename T>
void check_all_combs(uint32_t seed)
{
    check_comb_variant<T>(
        [](const T* s1, const T* s2, size_t l1, size_t l2, T* h, T* v) {
            rd::seaweed_comb<T>(s1, s2, l1, l2, h, v);
            return true;
        },
        SIZE_MAX, seed);
#ifdef RAPIDFUZZ_SIMD
    check_comb_variant<T>(
        [](const T* s1, const T* s2, size_t l1, size_t l2, T* h, T* v) {
            rd::seaweed_comb_simd<T>(s1, s2, l1, l2, h, v);
            return true;
        },
        SIZE_MAX, seed + 1);
    check_comb_variant<T>([](const T* s1, const T* s2, size_t l1, size_t l2, T* h,
                             T* v) { return rd::seaweed_comb_registers<T>(s1, s2, l1, l2, h, v); },
                          rd::SeaweedTraits<T>::register_rows(), seed + 2);
#endif
}

/* ---- 2. LCS tables ---------------------------------------------------------------------------------- */

/* compares all prefixes, windows and suffixes with the LCS of the substring */
template <typename T, typename C1, typename C2>
void check_lcs_tables(const C1& s1, const C2& s2)
{
    const size_t len1 = s1.size();
    const size_t len2 = s2.size();
    auto sub = [&](size_t first, size_t last) {
        return C2(s2.begin() + static_cast<std::ptrdiff_t>(first),
                  s2.begin() + static_cast<std::ptrdiff_t>(last));
    };

    rd::SeaweedLcs<T> lcs(rd::make_range(s1.data(), s1.data() + len1),
                          rd::make_range(s2.data(), s2.data() + len2));
    INFO("len1 = " << len1 << ", len2 = " << len2);
    for (size_t k = 1; k <= len1; ++k)
        REQUIRE(lcs.prefix_lcs(k) == rapidfuzz::lcs_seq_similarity(s1, sub(0, k)));
    for (size_t i = 0; i + len1 <= len2; ++i)
        REQUIRE(lcs.window_lcs(i) == rapidfuzz::lcs_seq_similarity(s1, sub(i, i + len1)));
    for (size_t i = len2 - len1; i < len2; ++i)
        REQUIRE(lcs.suffix_lcs(i) == rapidfuzz::lcs_seq_similarity(s1, sub(i, len2)));
}

template <typename T>
void check_lcs_tables_random(uint32_t seed)
{
    std::mt19937 gen(seed);
    for (int it = 0; it < 120; ++it) {
        size_t len1 = 1 + gen() % 70;
        size_t len2 = len1 + (it % 4 == 0 ? gen() % 2 : gen() % 150); /* includes len2 == len1 (+ 1) */
        size_t alphabet = 1 + gen() % 4;
        check_lcs_tables<T>(random_text(gen, len1, alphabet), random_text(gen, len2, alphabet));
    }

    /* characters that do not fit the strand type are numbered, see seaweed_char_ids */
    const uint32_t pool[] = {0xFFFFFFFFu, 0x10000u, 0x10001u, 1u, 0u};
    auto random_wide = [&](size_t len) {
        std::vector<uint32_t> v(len);
        for (auto& ch : v)
            ch = pool[gen() % 5];
        return v;
    };
    for (int it = 0; it < 30; ++it) {
        size_t len1 = 1 + gen() % 40;
        check_lcs_tables<T>(random_wide(len1), random_wide(len1 + gen() % 100));
    }
}

/* ---- 3. search on top of the tables ----------------------------------------------------------------- */

/* partial_ratio_seaweed_impl has to find the same alignment as the bit-parallel search. The reference
 * hashes the characters as the pattern match vector does (as uint64_t), which is also what makes
 * characters of different types equal. */
template <typename T, typename C1, typename C2>
void expect_matches_bitparallel(const C1& s1, const C2& s2, double cutoff)
{
    const size_t len1 = s1.size();
    const size_t len2 = s2.size();
    std::vector<uint64_t> u1(s1.begin(), s1.end()), u2(s2.begin(), s2.end());

    rapidfuzz::fuzz::CachedRatio<uint64_t> cached(u1.data(), u1.data() + len1);
    auto ru2 = rd::make_range(u2.data(), u2.data() + len2);
    fd::DirectPartialRatioProvider<const uint64_t*, const uint64_t*, uint64_t> direct{ru2, len1, cached};
    auto expected = fd::partial_ratio_search(len1, len2, direct, cutoff);

    auto actual = fd::partial_ratio_seaweed_impl<T>(rd::make_range(s1.data(), s1.data() + len1),
                                                    rd::make_range(s2.data(), s2.data() + len2), cutoff);

    INFO("len1 = " << len1 << ", len2 = " << len2 << ", cutoff = " << cutoff);
    REQUIRE(actual.score == expected.score);
    REQUIRE(actual.dest_start == expected.dest_start);
    REQUIRE(actual.dest_end == expected.dest_end);
}

/* ---- 4. public API ---------------------------------------------------------------------------------- */

/* best ratio of a against the windows, prefixes and suffixes of b, which is what partial_ratio maximizes.
 * Needs a.size() <= b.size() */
double naive_partial_ratio_oriented(const std::string& a, const std::string& b)
{
    double best = 0;
    auto consider = [&](size_t first, size_t last) {
        best = std::max(best, fuzz::ratio(a, b.substr(first, last - first)));
    };
    for (size_t i = 0; i + a.size() <= b.size(); ++i)
        consider(i, i + a.size());
    for (size_t k = 1; k < a.size(); ++k)
        consider(0, k);
    for (size_t i = b.size() - a.size() + 1; i < b.size(); ++i)
        consider(i, b.size());
    return best;
}

double naive_partial_ratio(const std::string& s1, const std::string& s2)
{
    const std::string& shorter = (s1.size() <= s2.size()) ? s1 : s2;
    const std::string& longer = (s1.size() <= s2.size()) ? s2 : s1;
    double best = naive_partial_ratio_oriented(shorter, longer);
    /* for equal lengths both strings are the needle */
    if (shorter.size() == longer.size()) best = std::max(best, naive_partial_ratio_oriented(longer, shorter));
    return best;
}

/* returns whether partial_ratio uses seaweed for these strings */
bool check_public_partial_ratio(const std::string& s1, const std::string& s2)
{
    const double expected = naive_partial_ratio(s1, s2);
    INFO("len1 = " << s1.size() << ", len2 = " << s2.size());

    auto alignment = fuzz::partial_ratio_alignment(s1, s2);
    score_test(expected, alignment.score);
    REQUIRE(fuzz::partial_ratio(s1, s2) == alignment.score);

    /* the alignment has to describe substrings that have this score */
    REQUIRE(alignment.src_end <= s1.size());
    REQUIRE(alignment.dest_end <= s2.size());
    score_test(alignment.score,
               fuzz::ratio(s1.substr(alignment.src_start, alignment.src_end - alignment.src_start),
                           s2.substr(alignment.dest_start, alignment.dest_end - alignment.dest_start)));

    /* score_cutoff: everything below it is reported as 0 */
    if (expected > 1) score_test(expected, fuzz::partial_ratio(s1, s2, expected - 0.5));
    if (expected < 99) REQUIRE(fuzz::partial_ratio(s1, s2, expected + 0.5) == 0.0);

    size_t shorter = std::min(s1.size(), s2.size());
    size_t longer = std::max(s1.size(), s2.size());
    return fd::use_seaweed(shorter, longer) && shorter + longer < rd::SeaweedTraits<Strand32>::max_strands();
}
} // namespace

TEST_CASE("seaweed comb matches the row loop")
{
    check_all_combs<Strand16>(1);
    check_all_combs<Strand32>(10);
    /* the scalar comb is only used (and valid) with unsigned strands, whatever the backend uses */
    for (auto seed : {20u, 21u}) {
        auto scalar16 = [](const uint16_t* s1, const uint16_t* s2, size_t l1, size_t l2, uint16_t* h,
                           uint16_t* v) {
            rd::seaweed_comb_scalar<uint16_t>(s1, s2, l1, l2, h, v);
            return true;
        };
        auto scalar32 = [](const uint32_t* s1, const uint32_t* s2, size_t l1, size_t l2, uint32_t* h,
                           uint32_t* v) {
            rd::seaweed_comb_scalar<uint32_t>(s1, s2, l1, l2, h, v);
            return true;
        };
        check_comb_variant<uint16_t>(scalar16, SIZE_MAX, seed);
        check_comb_variant<uint32_t>(scalar32, SIZE_MAX, seed);
    }
}

TEST_CASE("seaweed lcs tables match LCSseq")
{
    check_lcs_tables_random<Strand16>(30);
    check_lcs_tables_random<Strand32>(31);
}

TEST_CASE("seaweed partial_ratio matches the bit-parallel search")
{
    std::mt19937 gen(40);
    for (int it = 0; it < 300; ++it) {
        size_t len1 = 1 + gen() % 120;
        size_t len2 = len1 + (gen() % 3 == 0 ? 0 : gen() % 400);
        std::string s1 = random_text(gen, len1, 1 + gen() % 4);
        std::string s2 = random_text(gen, len2, 1 + gen() % 4);
        if (it % 4 == 0) s2.replace(gen() % (len2 - len1 + 1), len1, s1);
        double cutoff = (it % 2) ? 0.0 : static_cast<double>(gen() % 90);

        expect_matches_bitparallel<Strand16>(s1, s2, cutoff);
        expect_matches_bitparallel<Strand32>(s1, s2, cutoff);
    }

    /* mixed signedness: values around -1 / 0xFF / 0xFFFFFFFF are equal under operator== for some pairs */
    const uint32_t pool[] = {0xFFFFFFFFu, 0xFFu, 1u, 0u};
    for (int it = 0; it < 100; ++it) {
        std::vector<int8_t> s1(1 + gen() % 60);
        std::vector<uint32_t> s2(s1.size() + gen() % 200);
        for (auto& ch : s1)
            ch = static_cast<int8_t>(pool[gen() % 4]);
        for (auto& ch : s2)
            ch = pool[gen() % 4];
        expect_matches_bitparallel<Strand16>(s1, s2, 0.0);
        expect_matches_bitparallel<Strand32>(s1, s2, 0.0);
    }
}

TEST_CASE("seaweed partial_ratio with many strands matches the bit-parallel search")
{
    std::mt19937 gen(50);
    /* 16 bit lanes hold up to 2^16 strands with an unsigned max (AVX2, NEON) and 2^15 otherwise. A needle
     * of 40 characters uses the register kernel up to len2 = 65431 with AVX2, and the generic one after */
    const std::pair<size_t, size_t> sizes[] = {{300, 40000}, {40, 40000}, {40, 65400}, {40, 65450}};
    for (const auto& size : sizes) {
        std::string s1 = random_text(gen, size.first, 3);
        std::string s2 = random_text(gen, size.second, 3);
        s2.replace(size.second - 1000, size.first, s1);
        for (size_t i = 0; i < size.first; i += 7)
            s2[size.second - 1000 + i] = 'a';

        if (size.first + size.second < rd::SeaweedTraits<Strand16>::max_strands())
            expect_matches_bitparallel<Strand16>(s1, s2, 0.0);
        expect_matches_bitparallel<Strand32>(s1, s2, 0.0);
    }
}

TEST_CASE("partial_ratio matches a naive implementation where it uses seaweed")
{
    std::mt19937 gen(60);
    /* covers the register kernel, the generic one and (needle >= 192) the scalar one, with equal lengths and
     * much longer haystacks. The last one needs more than 16 bit strands */
    const std::pair<size_t, size_t> sizes[] = {{48, 48},   {48, 49},   {50, 60},   {64, 200},  {65, 300},
                                               {100, 300}, {200, 200}, {200, 260}, {250, 700}, {400, 66000}};
    size_t seaweed_cases = 0;
    for (const auto& size : sizes) {
        for (size_t alphabet : {size_t(2), size_t(4), size_t(26)}) {
            std::string s1 = random_text(gen, size.first, alphabet);
            std::string s2 = random_text(gen, size.second, alphabet);
            /* plant a noisy copy of s1 (and of the start of it at the end), so that there is a good match */
            std::string copy = s1;
            for (size_t i = 0; i < copy.size(); i += 9)
                copy[i] = 'z';
            s2.replace(gen() % (size.second - size.first + 1), size.first, copy);
            s2.replace(size.second - size.first / 2, size.first / 2, s1.substr(0, size.first / 2));

            /* both argument orders */
            seaweed_cases += check_public_partial_ratio(s1, s2);
            seaweed_cases += check_public_partial_ratio(s2, s1);
        }
    }
    /* make sure that the test does not silently stop covering the seaweed path */
    REQUIRE(seaweed_cases > 0);
}

#ifdef RAPIDFUZZ_SIMD
TEST_CASE("MultiQRatioShort validates score_count on empty query and rejects overlong inserts")
{
    rapidfuzz::fuzz::experimental::MultiQRatioShort<8> scorer(4);
    REQUIRE_THROWS_AS(scorer.insert(std::string(9, 'a')), std::invalid_argument);
    scorer.insert(std::string("alpha"));
    scorer.insert(std::string("beta"));
    scorer.insert(std::string("gamma"));
    scorer.insert(std::string("delta"));

    std::vector<double> small_scores(1, -1.0);
    REQUIRE_THROWS_AS(scorer.similarity(small_scores.data(), small_scores.size(), std::string("")),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.similarity(nullptr, 0, std::string("")), std::invalid_argument);
    REQUIRE_THROWS_AS(scorer.similarity(small_scores.data(), small_scores.size(), std::string("alpha")),
                      std::invalid_argument);

    std::vector<double> scores(scorer.result_count(), -1.0);
    scorer.similarity(scores.data(), scores.size(), std::string(""));
    for (size_t i = 0; i < scorer.result_count(); ++i)
        REQUIRE(scores[i] == 0.0);
}
#endif

#ifdef RAPIDFUZZ_SIMD
template <typename Scorer, typename... Args>
static void require_static_result_count(Args... args)
{
    for (size_t count : {size_t(0), size_t(1), size_t(31), size_t(32), size_t(33)}) {
        Scorer scorer(count, args...);
        REQUIRE(Scorer::result_count(count) == scorer.result_count());
    }

    static_assert(Scorer::result_count(1) >= 1, "");
}

template <int MaxLen>
static void require_static_result_count_short()
{
    namespace multi = rapidfuzz::experimental;
    require_static_result_count<multi::MultiLevenshteinShort<MaxLen>>();
    require_static_result_count<multi::MultiOSAShort<MaxLen>>();
    require_static_result_count<multi::MultiDamerauLevenshteinShort<MaxLen>>();
    require_static_result_count<multi::MultiLCSseqShort<MaxLen>>();
    require_static_result_count<multi::MultiIndelShort<MaxLen>>();
    require_static_result_count<multi::MultiJaroShort<MaxLen>>();
    require_static_result_count<multi::MultiJaroWinklerShort<MaxLen>>();
    require_static_result_count<fuzz::experimental::MultiRatioShort<MaxLen>>();
    require_static_result_count<fuzz::experimental::MultiTokenSortRatioShort<MaxLen>>();
    require_static_result_count<fuzz::experimental::MultiQRatioShort<MaxLen>>();
}

TEST_CASE("Multi scorers know their result_count at compile time")
{
    namespace multi = rapidfuzz::experimental;
    require_static_result_count_short<8>();
    require_static_result_count_short<16>();
    require_static_result_count_short<32>();
    require_static_result_count_short<64>();
    require_static_result_count<multi::MultiLevenshteinLong>();
    require_static_result_count<multi::MultiOSALong>();
    require_static_result_count<multi::MultiDamerauLevenshteinLong>();
    require_static_result_count<multi::MultiLCSseqLong>();
    require_static_result_count<multi::MultiIndelLong>();
    require_static_result_count<fuzz::experimental::MultiRatioLong>();
    require_static_result_count<fuzz::experimental::MultiTokenSortRatioLong>();
    require_static_result_count<fuzz::experimental::MultiQRatioLong>();
    require_static_result_count<multi::MultiLevenshteinSmallBand<3>>(size_t(100));
    require_static_result_count<multi::MultiLevenshteinSmallBand<7>>(size_t(100));
    require_static_result_count<multi::MultiLevenshteinSmallBand<15>>(size_t(100));
    require_static_result_count<multi::MultiLCSseqSmallBand<3>>(size_t(100));
    require_static_result_count<multi::MultiLCSseqSmallBand<7>>(size_t(100));
    require_static_result_count<multi::MultiLCSseqSmallBand<15>>(size_t(100));
    require_static_result_count<multi::MultiIndelSmallBand<3>>(size_t(100));
    require_static_result_count<multi::MultiIndelSmallBand<7>>(size_t(100));
    require_static_result_count<multi::MultiIndelSmallBand<15>>(size_t(100));
}

template <typename MultiScorer, typename Scorer>
static void check_multi_ratio_long(const std::vector<std::string>& strings, const Scorer& ratio)
{
    MultiScorer scorer(strings.size());
    for (const auto& str : strings)
        scorer.insert(str);

    std::vector<double> results(scorer.result_count());
    for (const auto& s2 : strings) {
        for (double cutoff : {0.0, 30.0, 60.0, 85.0, 100.0}) {
            scorer.similarity(&results[0], results.size(), s2, cutoff);
            for (size_t i = 0; i < strings.size(); ++i)
                REQUIRE(results[i] == ratio(strings[i], s2, cutoff));
        }
    }

    std::vector<double> too_small(scorer.result_count() - 1);
    REQUIRE_THROWS_AS(scorer.similarity(too_small.data(), too_small.size(), strings[0]),
                      std::invalid_argument);
}

TEST_CASE("Multi ratios for strings of any length")
{
    /* words in a different order, and both short and long strings in the same group */
    std::mt19937 gen(42);
    std::vector<std::string> strings = {"", " ", "a", "new york mets"};
    static const size_t word_counts[] = {5, 12, 13, 25, 26, 100, 200};
    for (size_t words : word_counts) {
        for (int variant = 0; variant < 2; ++variant) {
            std::string str;
            for (size_t i = 0; i < words; ++i) {
                if (i) str += ' ';
                for (int j = 0; j < 4; ++j)
                    str += static_cast<char>('a' + gen() % 3);
            }
            strings.push_back(str);
            strings.push_back(str.substr(str.size() / 3) + " " + str.substr(0, str.size() / 3));
        }
    }

    using Ratio = double (*)(const std::string&, const std::string&, double);
    check_multi_ratio_long<fuzz::experimental::MultiRatioLong>(strings, Ratio(fuzz::ratio));
    check_multi_ratio_long<fuzz::experimental::MultiTokenSortRatioLong>(strings,
                                                                        Ratio(fuzz::token_sort_ratio));
    check_multi_ratio_long<fuzz::experimental::MultiQRatioLong>(strings, Ratio(fuzz::QRatio));
}
#endif

template <typename Scorer>
void check_copy_of_cached_scorer()
{
    const std::string s1 = "the quick brown fox jumps over the lazy dog";
    const std::string queries[] = {"lazy dog the quick fox", "a quick brown dog jumps", "brown brown fox"};

    std::unique_ptr<Scorer> original(new Scorer(s1));
    Scorer copy(*original);
    Scorer assigned{std::string("unrelated text")};
    assigned = *original;
    double expected[3];
    for (int i = 0; i < 3; ++i)
        expected[i] = original->similarity(queries[i]);

    /* destroy the original and overwrite the memory it used */
    original.reset();
    std::vector<std::string> junk(64, std::string(s1.size(), 'z'));

    for (int i = 0; i < 3; ++i) {
        REQUIRE(copy.similarity(queries[i]) == expected[i]);
        REQUIRE(assigned.similarity(queries[i]) == expected[i]);
    }

    /* copies of copies, and self assignment */
    Scorer copy2(copy);
    /* assign through a reference to avoid -Wself-assign-overloaded */
    const Scorer& self = copy;
    copy = self;
    Scorer moved(std::move(copy2));
    for (int i = 0; i < 3; ++i) {
        REQUIRE(copy.similarity(queries[i]) == expected[i]);
        REQUIRE(moved.similarity(queries[i]) == expected[i]);
    }
}

TEST_CASE("copies of cached token scorers stay valid after the original is destroyed")
{
    check_copy_of_cached_scorer<fuzz::CachedTokenSetRatio<char>>();
    check_copy_of_cached_scorer<fuzz::CachedPartialTokenSetRatio<char>>();
    check_copy_of_cached_scorer<fuzz::CachedTokenRatio<char>>();
    check_copy_of_cached_scorer<fuzz::CachedPartialTokenRatio<char>>();
    check_copy_of_cached_scorer<fuzz::CachedWRatio<char>>();
}

TEST_CASE("scores at exactly score_cutoff are kept")
{
    for (size_t len1 = 1; len1 <= 40; ++len1) {
        for (size_t len2 = 1; len2 <= 40; ++len2) {
            for (size_t common = 1; common <= std::min(len1, len2); ++common) {
                std::string a(len1, 'x');
                std::string b(len2, 'y');
                for (size_t i = 0; i < common; ++i)
                    a[i] = b[i] = 'c';

                const double exact = 200.0 * static_cast<double>(common) / static_cast<double>(len1 + len2);
                REQUIRE(fuzz::ratio(a, b) == exact);
                REQUIRE(fuzz::ratio(a, b, exact) == exact);
                REQUIRE(fuzz::CachedRatio<char>(a).similarity(b, exact) == exact);
                REQUIRE(fuzz::QRatio(a, b, exact) == exact);
                REQUIRE(fuzz::token_sort_ratio(a, b, exact) == exact);
                REQUIRE(fuzz::partial_ratio(a, b, exact) >= exact);

                const double norm_sim = rapidfuzz::indel_normalized_similarity(a, b);
                REQUIRE(norm_sim == 2.0 * static_cast<double>(common) / static_cast<double>(len1 + len2));
                REQUIRE(rapidfuzz::indel_normalized_similarity(a, b, norm_sim) == norm_sim);
                REQUIRE(rapidfuzz::CachedIndel<char>(a).normalized_similarity(b, norm_sim) == norm_sim);
            }
        }
    }
}

TEST_CASE("token scorers sort char like unsigned char")
{
    /* the bytes of the first token are negative in a signed char */
    std::string s1 = "\xc3\xa9t\xc3\xa9 abc zzz";
    std::vector<unsigned char> s2(s1.begin(), s1.end());

    REQUIRE(rapidfuzz::fuzz::token_sort_ratio(s1, s2) == 100.0);
    REQUIRE(rapidfuzz::fuzz::partial_token_sort_ratio(s1, s2) == 100.0);
    REQUIRE(rapidfuzz::fuzz::CachedTokenSortRatio<char>(s1).similarity(s2) == 100.0);
    REQUIRE(rapidfuzz::fuzz::CachedPartialTokenSortRatio<char>(s1).similarity(s2) == 100.0);
}
