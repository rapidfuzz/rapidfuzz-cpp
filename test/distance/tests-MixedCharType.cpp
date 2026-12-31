#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_test_macros.hpp>
#endif

#include <cmath>
#include <cstdint>
#include <list>
#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/fuzz.hpp>
#include <string>
#include <vector>

namespace {

bool near(double a, double b)
{
    return std::abs(a - b) < 1e-9;
}

template <typename Editops>
void check_editops(const Editops& ops, size_t dist, size_t len1, size_t len2)
{
    REQUIRE(ops.size() == dist);
    for (const auto& op : ops) {
        REQUIRE(op.src_pos <= len1);
        REQUIRE(op.dest_pos <= len2);
    }
}

} // namespace

TEST_CASE("char and char32_t: high characters are equal")
{
    REQUIRE(rapidfuzz::levenshtein_distance(std::string("\xe9"), std::u32string(U"\u00e9")) == 0);
    REQUIRE(rapidfuzz::levenshtein_distance(std::string("a\xe9"), std::u32string(U"b\u00e9")) == 1);
    REQUIRE(rapidfuzz::levenshtein_distance(std::string("\xe9"), std::wstring(L"\u00e9")) == 0);
    REQUIRE(rapidfuzz::levenshtein_distance(std::string("\xe9"), std::u16string(u"\u00e9")) == 0);
    REQUIRE(rapidfuzz::levenshtein_distance(std::string("\xe9"), std::vector<uint8_t>{0xe9}) == 0);
    /* iterators which can not be converted to a pointer */
    std::list<char> list = {'a', '\xe9'};
    std::u32string s2 = U"b\u00e9";
    REQUIRE(rapidfuzz::levenshtein_distance(list.begin(), list.end(), s2.begin(), s2.end()) == 1);
}

TEST_CASE("char and char32_t: levenshtein_editops stays inside of its buffer")
{
    std::string s1 = "a\xe9";
    std::u32string s2 = U"b\u00e9";
    check_editops(rapidfuzz::levenshtein_editops(s1, s2), 1, s1.size(), s2.size());
    check_editops(rapidfuzz::levenshtein_editops(s2, s1), 1, s2.size(), s1.size());
}

TEST_CASE("char and char32_t: osa_editops stays inside of its buffer")
{
    std::string s1 = "a\xe9";
    std::u32string s2 = U"b\u00e9";
    check_editops(rapidfuzz::osa_editops(s1, s2), 1, s1.size(), s2.size());
    check_editops(rapidfuzz::osa_editops(s2, s1), 1, s2.size(), s1.size());
}

TEST_CASE("char and char32_t: indel_editops and lcs_seq_editops")
{
    std::string s1 = "a\xe9";
    std::u32string s2 = U"b\u00e9";
    check_editops(rapidfuzz::indel_editops(s1, s2), 2, s1.size(), s2.size());
    check_editops(rapidfuzz::lcs_seq_editops(s1, s2), 2, s1.size(), s2.size());
}

TEST_CASE("char and char32_t: damerau_levenshtein_editops")
{
    std::string s1 = "ka\xe9";
    std::u32string s2 = U"ca\u00e9";
    check_editops(rapidfuzz::damerau_levenshtein_editops(s1, s2), 1, s1.size(), s2.size());
}

TEST_CASE("char and char32_t: distances are independent of score_cutoff")
{
    SECTION("levenshtein")
    {
        std::string s1 = "\xe9\xe8"
                         "a ";
        std::u32string s2 = U"\u00e9";
        REQUIRE(rapidfuzz::levenshtein_distance(s1, s2) == 3);
        REQUIRE(rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, 3) == 3);
    }
    SECTION("indel")
    {
        std::string s1 = "\xe8";
        std::u32string s2 = U"\u00e9\u00e9\u00e8"
                            "b";
        REQUIRE(rapidfuzz::indel_distance(s1, s2) == 3);
        REQUIRE(rapidfuzz::indel_distance(s1, s2, 3) == 3);
    }
    SECTION("lcs_seq")
    {
        std::string s1 = "\xe8 b ";
        std::u32string s2 = U"\u00e8";
        REQUIRE(rapidfuzz::lcs_seq_distance(s1, s2) == 3);
        REQUIRE(rapidfuzz::lcs_seq_distance(s1, s2, 3) == 3);
    }
}

TEST_CASE("char and char32_t: fuzz scorers are independent of score_cutoff")
{
    using namespace rapidfuzz;
    SECTION("ratio")
    {
        std::string s1 = "\xe9"
                         "a";
        std::u32string s2 = U"\u00e9"
                            "ba";
        REQUIRE(near(fuzz::ratio(s1, s2), 80.0));
        REQUIRE(near(fuzz::ratio(s1, s2, 50), 80.0));
    }
    SECTION("QRatio")
    {
        std::string s1 = "\xe9"
                         "b";
        std::u32string s2 = U"b\u00e9"
                            "b";
        REQUIRE(near(fuzz::QRatio(s1, s2, 50), 80.0));
    }
    SECTION("partial_ratio")
    {
        std::string s1 = "  \xe8"
                         "b";
        std::u32string s2 = U"a\u00e8"
                            "b\u00e9";
        REQUIRE(near(fuzz::partial_ratio(s1, s2, 50), fuzz::partial_ratio(s1, s2)));
        REQUIRE(fuzz::partial_ratio(s1, s2, 50) > 50);
    }
    SECTION("token_sort_ratio")
    {
        std::string s1 = "\xe8\xe8";
        std::u32string s2 = U"\u00e8\u00e8"
                            "a";
        REQUIRE(near(fuzz::token_sort_ratio(s1, s2, 50), 80.0));
    }
    SECTION("token_set_ratio")
    {
        std::string s1 = "\xe9"
                         "a";
        std::u32string s2 = U"\u00e8\u00e9"
                            "a";
        REQUIRE(near(fuzz::token_set_ratio(s1, s2, 50), 80.0));
    }
    SECTION("token_ratio")
    {
        std::string s1 = "a\xe8\xe9";
        std::u32string s2 = U"a\u00e9";
        REQUIRE(near(fuzz::token_ratio(s1, s2, 50), 80.0));
    }
    SECTION("partial_token_ratio")
    {
        std::string s1 = "\xe8"
                         "b a";
        std::u32string s2 = U"a\u00e8"
                            "b\u00e9";
        REQUIRE(near(fuzz::partial_token_ratio(s1, s2, 50), fuzz::partial_token_ratio(s1, s2)));
        REQUIRE(fuzz::partial_token_ratio(s1, s2, 50) > 50);
    }
    SECTION("WRatio")
    {
        std::string s1 = "\xe9 ";
        std::u32string s2 = U"\u00e8\u00e9 ";
        REQUIRE(near(fuzz::WRatio(s1, s2, 50), fuzz::WRatio(s1, s2)));
    }
}

TEST_CASE("int32_t and uint32_t: negative values are not equal to large unsigned values")
{
    std::vector<int32_t> s1 = {5, -1, 6, 7, -1};
    std::vector<uint32_t> s2 = {8, 0xFFFFFFFFu, 6, 9, 0xFFFFFFFFu};

    /* only the 6 matches */
    REQUIRE(rapidfuzz::levenshtein_distance(s1, s2) == 4);
    REQUIRE(rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, 4) == 4);
    REQUIRE(rapidfuzz::indel_distance(s1, s2) == 8);
    REQUIRE(rapidfuzz::lcs_seq_distance(s1, s2) == 4);
    REQUIRE(rapidfuzz::osa_distance(s1, s2) == 4);
    REQUIRE(rapidfuzz::damerau_levenshtein_distance(s1, s2) == 4);
    REQUIRE(rapidfuzz::hamming_distance(s1, s2) == 4);
    check_editops(rapidfuzz::levenshtein_editops(s1, s2), 4, s1.size(), s2.size());
    check_editops(rapidfuzz::osa_editops(s1, s2), 4, s1.size(), s2.size());

    /* the trailing pair used to be removed as common suffix, since -1 == 0xFFFFFFFF */
    std::vector<int32_t> t1 = {-1};
    std::vector<uint32_t> t2 = {0xFFFFFFFFu};
    REQUIRE(rapidfuzz::levenshtein_distance(t1, t2) == 1);
    /* same type and same sign still match */
    REQUIRE(rapidfuzz::levenshtein_distance(t1, std::vector<int64_t>{-1}) == 0);
    REQUIRE(rapidfuzz::levenshtein_distance(t2, std::vector<uint64_t>{0xFFFFFFFFu}) == 0);
}
