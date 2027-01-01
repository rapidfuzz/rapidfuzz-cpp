#include "rapidfuzz/details/Range.hpp"

#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_approx.hpp>
#    include <catch2/catch_test_macros.hpp>
#    include <catch2/matchers/catch_matchers.hpp>
#endif

#include <array>
#include <cstdint>
#include <deque>
#include <iterator>
#include <limits>
#include <list>
#if __has_include(<ranges>)
#    include <ranges>
#endif
#include <random>
#include <rapidfuzz/details/GrowingHashmap.hpp>
#include <rapidfuzz/details/common.hpp>
#include <rapidfuzz/distance.hpp>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

TEST_CASE("joining sorted tokens and their set decomposition")
{
    const std::string left = "  red   blue red  ";
    const std::string right = "green blue";
    auto a = rapidfuzz::detail::sorted_split(left.begin(), left.end());
    auto b = rapidfuzz::detail::sorted_split(right.begin(), right.end());
    auto parts = rapidfuzz::detail::set_decomposition(a, b);

    auto as_string = [](const std::vector<unsigned char>& chars) {
        return std::string(chars.begin(), chars.end());
    };
    CHECK(as_string(a.join()) == "blue red red");
    CHECK(as_string(b.join()) == "blue green");
    CHECK(as_string(parts.intersection.join()) == "blue");
    CHECK(as_string(parts.difference_ab.join()) == "red");
    CHECK(as_string(parts.difference_ba.join()) == "green");
}

TEST_CASE("remove affix")
{
    std::string s1 = "aabbbbaaaa";
    std::string s2 = "aaabbbbaaaaa";

    {
        auto s1_ = rapidfuzz::detail::make_range(s1);
        auto s2_ = rapidfuzz::detail::make_range(s2);
        REQUIRE(rapidfuzz::detail::remove_common_prefix(s1_, s2_) == 2);
        REQUIRE(s1_ == rapidfuzz::detail::make_range("bbbbaaaa"));
        REQUIRE(s2_ == rapidfuzz::detail::make_range("abbbbaaaaa"));
    }

    {
        auto s1_ = rapidfuzz::detail::make_range(s1);
        auto s2_ = rapidfuzz::detail::make_range(s2);
        REQUIRE(rapidfuzz::detail::remove_common_suffix(s1_, s2_) == 4);
        REQUIRE(s1_ == rapidfuzz::detail::make_range("aabbbb"));
        REQUIRE(s2_ == rapidfuzz::detail::make_range("aaabbbba"));
    }

    {
        auto s1_ = rapidfuzz::detail::make_range(s1);
        auto s2_ = rapidfuzz::detail::make_range(s2);
        auto affix = rapidfuzz::detail::remove_common_affix(s1_, s2_);
        REQUIRE(affix.prefix_len == 2);
        REQUIRE(affix.suffix_len == 4);
        REQUIRE(s1_ == rapidfuzz::detail::make_range("bbbb"));
        REQUIRE(s2_ == rapidfuzz::detail::make_range("abbbba"));
    }
}

TEST_CASE("apply editops / opcodes that do not fit the strings")
{
    using rapidfuzz::EditType;

    /* valid positions for the string lengths, but each insert is followed by a match,
     * so the result is longer than len1 + len2 */
    {
        rapidfuzz::Editops ops;
        ops.set_src_len(4);
        ops.set_dest_len(1);
        for (size_t i = 0; i < 4; ++i)
            ops.emplace_back(EditType::Insert, i, 0);

        std::string s1 = "aaaa";
        std::string s2 = "b";
        REQUIRE(ops.apply<std::basic_string<char>>(s1, s2) == "babababa");
        REQUIRE(ops.apply<std::vector<uint32_t>>(s1, s2).size() == 8);
    }

    /* repeated ranges that are all valid, but make the result longer than len1 + len2 */
    {
        rapidfuzz::Opcodes ops;
        ops.set_src_len(2);
        ops.set_dest_len(2);
        for (size_t i = 0; i < 5; ++i)
            ops.emplace_back(EditType::None, 0, 2, 0, 2);

        std::string s1 = "ab";
        std::string s2 = "cd";
        REQUIRE(ops.apply<std::basic_string<char>>(s1, s2) == "ababababab");
        REQUIRE(ops.apply<std::vector<uint32_t>>(s1, s2).size() == 10);
    }

    /* positions outside of the passed strings */
    {
        std::string s1 = "a";
        std::string s2 = "b";

        rapidfuzz::Editops insert_ops;
        insert_ops.set_src_len(0);
        insert_ops.set_dest_len(10);
        insert_ops.emplace_back(EditType::Insert, 0, 5);
        REQUIRE_THROWS_AS(insert_ops.apply<std::basic_string<char>>(s1, s2), std::out_of_range);

        rapidfuzz::Editops replace_ops;
        replace_ops.set_src_len(100);
        replace_ops.set_dest_len(100);
        replace_ops.emplace_back(EditType::Replace, 50, 0);
        REQUIRE_THROWS_AS(replace_ops.apply<std::vector<uint32_t>>(s1, s2), std::out_of_range);

        rapidfuzz::Opcodes equal_ops;
        equal_ops.set_src_len(100);
        equal_ops.set_dest_len(100);
        equal_ops.emplace_back(EditType::None, 0, 100, 0, 100);
        REQUIRE_THROWS_AS(equal_ops.apply<std::basic_string<char>>(s1, s2), std::out_of_range);

        rapidfuzz::Opcodes insert_opcodes;
        insert_opcodes.set_src_len(0);
        insert_opcodes.set_dest_len(100);
        insert_opcodes.emplace_back(EditType::Insert, 0, 0, 0, 100);
        REQUIRE_THROWS_AS(insert_opcodes.apply<std::vector<uint32_t>>(s1, s2), std::out_of_range);
    }

    /* the source string ends before characters that are replaced / deleted / transposed */
    {
        auto replace_ops = rapidfuzz::levenshtein_editops(std::string("abcdef"), std::string("abcdXY"));
        REQUIRE_THROWS_AS(replace_ops.apply<std::string>("1234", "abcdXY"), std::out_of_range);
        REQUIRE_THROWS_AS(replace_ops.apply<std::string>("12345", "abcdXY"), std::out_of_range);
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(replace_ops).apply<std::string>("1234", "abcdXY"),
                          std::out_of_range);

        auto delete_ops = rapidfuzz::levenshtein_editops(std::string("ab"), std::string(""));
        REQUIRE_THROWS_AS(delete_ops.apply<std::string>("a", ""), std::out_of_range);
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(delete_ops).apply<std::string>("a", ""), std::out_of_range);

        rapidfuzz::Opcodes transpose_opcodes;
        transpose_opcodes.set_src_len(2);
        transpose_opcodes.set_dest_len(2);
        transpose_opcodes.emplace_back(EditType::Transpose, 0, 2, 0, 2);
        REQUIRE_THROWS_AS(transpose_opcodes.apply<std::string>("a", "ba"), std::out_of_range);
    }
}

TEST_CASE("converting the remaining editops to opcodes keeps the whole suffix")
{
    std::string s1 = "cat";
    std::string s2 = "coat";
    auto ops = rapidfuzz::levenshtein_editops(s1, s2);
    auto mid = ops.apply<std::string>(s1, s2);
    auto rest = ops.remove_subsequence(ops);
    REQUIRE(rapidfuzz::Opcodes(rest).apply<std::string>(mid, s2) == s2);
}

TEST_CASE("moved-from editops / opcodes are empty")
{
    const auto editops = rapidfuzz::levenshtein_editops(std::string("cat"), std::string("coat"));
    const rapidfuzz::Opcodes opcodes = editops;

    {
        rapidfuzz::Editops src = editops;
        rapidfuzz::Editops dest = std::move(src);
        REQUIRE(dest == editops);
        REQUIRE(src.empty());
        REQUIRE(src.get_src_len() == 0);
        REQUIRE(src.get_dest_len() == 0);

        src = std::move(dest);
        REQUIRE(src == editops);
        REQUIRE(dest.empty());
        REQUIRE(dest.get_src_len() == 0);
        REQUIRE(dest.get_dest_len() == 0);
    }

    {
        rapidfuzz::Opcodes src = opcodes;
        rapidfuzz::Opcodes dest = std::move(src);
        REQUIRE(dest == opcodes);
        REQUIRE(src.empty());
        REQUIRE(src.get_src_len() == 0);
        REQUIRE(src.get_dest_len() == 0);

        src = std::move(dest);
        REQUIRE(src == opcodes);
        REQUIRE(dest.empty());
        REQUIRE(dest.get_src_len() == 0);
        REQUIRE(dest.get_dest_len() == 0);
    }
}

TEST_CASE("slicing with a step past the end only selects the first element")
{
    const int step = std::numeric_limits<int>::max();

    auto ops = rapidfuzz::levenshtein_editops(std::string("aaaa"), std::string("bbbb"));
    auto ops_slice = ops.slice(1, 4, step);
    REQUIRE(ops_slice.size() == 1);
    REQUIRE(ops_slice[0] == ops[1]);

    rapidfuzz::Opcodes opcodes(rapidfuzz::levenshtein_editops(std::string("abab"), std::string("acac")));
    auto opcodes_slice = opcodes.slice(1, 4, step);
    REQUIRE(opcodes_slice.size() == 1);
    REQUIRE(opcodes_slice[0] == opcodes[1]);
}

TEST_CASE("converting editops that move backwards to opcodes throws")
{
    using rapidfuzz::EditType;
    auto to_opcodes = [](size_t src_len, size_t dest_len, std::initializer_list<rapidfuzz::EditOp> list) {
        rapidfuzz::Editops ops;
        ops.set_src_len(src_len);
        ops.set_dest_len(dest_len);
        ops.insert(ops.end(), list);
        return rapidfuzz::Opcodes(ops);
    };

    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Replace, 3, 3}, {EditType::Replace, 0, 0}}),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Replace, 3, 3}, {EditType::Replace, 0, 5}}),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Replace, 3, 3}, {EditType::Replace, 5, 0}}),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(
        to_opcodes(6, 6, {{EditType::Transpose, 2, 2, 3, 3}, {EditType::Transpose, 0, 0, 1, 1}}),
        std::invalid_argument);

    /* the strings end before the last editop does */
    REQUIRE_THROWS_AS(to_opcodes(2, 6, {{EditType::Replace, 3, 3}}), std::invalid_argument);
    REQUIRE_THROWS_AS(to_opcodes(6, 2, {{EditType::Replace, 3, 3}}), std::invalid_argument);

    /* positions at SIZE_MAX, where the end of the opcode overflows to 0 */
    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Delete, SIZE_MAX, 0}, {EditType::Delete, 0, 0}}),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Insert, 0, SIZE_MAX}}), std::invalid_argument);
    REQUIRE_THROWS_AS(to_opcodes(6, 6, {{EditType::Transpose, SIZE_MAX - 1, 0, SIZE_MAX, 1}}),
                      std::invalid_argument);
}

TEST_CASE("converting opcodes to editops respects both ranges")
{
    using rapidfuzz::EditType;

    SECTION("replace with ranges of different length")
    {
        std::string s1 = "cat";
        std::string s2 = "court";

        rapidfuzz::Opcodes opcodes;
        opcodes.set_src_len(3);
        opcodes.set_dest_len(5);
        opcodes.emplace_back(EditType::None, 0, 1, 0, 1);
        opcodes.emplace_back(EditType::Replace, 1, 2, 1, 4);
        opcodes.emplace_back(EditType::None, 2, 3, 4, 5);

        rapidfuzz::Editops expected;
        expected.set_src_len(3);
        expected.set_dest_len(5);
        expected.emplace_back(EditType::Replace, 1, 1);
        expected.emplace_back(EditType::Insert, 2, 2);
        expected.emplace_back(EditType::Insert, 2, 3);

        REQUIRE(rapidfuzz::Editops(opcodes) == expected);
        REQUIRE(rapidfuzz::Editops(opcodes).apply<std::string>(s1, s2) == s2);
        REQUIRE(rapidfuzz::Editops(opcodes.inverse()) == expected.inverse());
        REQUIRE(rapidfuzz::Editops(opcodes.inverse()).apply<std::string>(s2, s1) == s1);
    }

    SECTION("invalid ranges")
    {
        std::vector<rapidfuzz::Opcode> invalid = {
            /* an insert that has a source range, a delete that has a destination range */
            {EditType::Insert, 1, 2, 1, 3},
            {EditType::Delete, 1, 3, 1, 2},
            /* ranges that end before they begin */
            {EditType::Replace, 0, 3, 2, 1},
            {EditType::Replace, 2, 1, 0, 3},
            {EditType::Insert, 1, 1, 3, 1},
            {EditType::Delete, 3, 1, 1, 1},
            {EditType::Transpose, 3, 1, 0, 2},
        };

        for (const auto& op : invalid)
            REQUIRE_THROWS_AS(rapidfuzz::Editops(rapidfuzz::Opcodes(1, op)), std::invalid_argument);
    }
}

TEST_CASE("remove_subsequence rejects remaining editops that do not fit the source string")
{
    using rapidfuzz::EditType;
    rapidfuzz::Editops ops;
    ops.set_src_len(4);
    ops.set_dest_len(6);

    SECTION("src_pos in front of the string")
    {
        ops.emplace_back(EditType::Delete, 0, 0);
        ops.emplace_back(EditType::Delete, 0, 1);
        ops.emplace_back(EditType::Replace, 1, 1);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops.slice(0, 2)), std::invalid_argument);
    }

    SECTION("src_pos behind the string")
    {
        ops.emplace_back(EditType::Replace, 3, 0);
        ops.emplace_back(EditType::Delete, 3, 1);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops.slice(1, 2)), std::invalid_argument);
    }

    SECTION("src_pos overflows")
    {
        ops.emplace_back(EditType::Insert, 0, 0);
        ops.emplace_back(EditType::Replace, SIZE_MAX, 1);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops.slice(0, 1)), std::invalid_argument);
    }

    SECTION("src_pos2 in front of the string")
    {
        ops.emplace_back(EditType::Transpose, 0, 2, 1, 3);
        ops.emplace_back(EditType::Delete, 0, 4);
        ops.emplace_back(EditType::Delete, 0, 5);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops.slice(1, 3)), std::invalid_argument);
    }

    SECTION("src_pos2 behind the string")
    {
        ops.emplace_back(EditType::Transpose, 0, 0, 3, 1);
        ops.emplace_back(EditType::Delete, 3, 2);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops.slice(1, 2)), std::invalid_argument);
    }

    SECTION("src_len")
    {
        for (size_t i = 0; i < 5; ++i)
            ops.emplace_back(EditType::Delete, 0, i);
        REQUIRE_THROWS_AS(ops.remove_subsequence(ops), std::invalid_argument);
    }

    SECTION("an Insert can be at the end of the string")
    {
        ops.emplace_back(EditType::Delete, 3, 3);
        ops.emplace_back(EditType::Insert, 4, 3);
        auto rest = ops.remove_subsequence(ops.slice(0, 1));
        REQUIRE(rest.get_src_len() == 3);
        REQUIRE(rest[0] == rapidfuzz::EditOp(EditType::Insert, 3, 3));
    }
}

namespace {
struct Alignment {
    std::string s1;
    std::string s2;
    rapidfuzz::Editops ops;
};

/*
 * Builds a random alignment, that can contain transpositions in the form an optimal Damerau-Levenshtein
 * alignment has them: the characters between the transposed characters are either deleted or inserted,
 * but never both.
 */
Alignment random_alignment(std::mt19937& engine)
{
    using rapidfuzz::EditType;
    Alignment res;
    size_t si = 0;
    size_t di = 0;
    auto rc = [&]() { return static_cast<char>('a' + engine() % 5); };

    for (size_t segments = 1 + engine() % 6; segments > 0; --segments) {
        switch (engine() % 6) {
        case 0:
        {
            char c = rc();
            res.s1 += c;
            res.s2 += c;
            si++;
            di++;
            break;
        }
        case 1:
            res.s1 += rc();
            res.s2 += rc();
            res.ops.emplace_back(EditType::Replace, si++, di++);
            break;
        case 2:
            res.s1 += rc();
            res.ops.emplace_back(EditType::Delete, si++, di);
            break;
        case 3:
            res.s2 += rc();
            res.ops.emplace_back(EditType::Insert, si, di++);
            break;
        case 4:
        {
            /* transposition with deleted characters between */
            size_t gap = engine() % 3;
            char a = rc();
            char b = rc();
            res.s1 += a;
            for (size_t j = 0; j < gap; ++j)
                res.s1 += rc();
            res.s1 += b;
            res.s2 += b;
            res.s2 += a;
            res.ops.emplace_back(EditType::Transpose, si, di, si + gap + 1, di + 1);
            for (size_t j = 1; j <= gap; ++j)
                res.ops.emplace_back(EditType::Delete, si + j, di + 1);
            si += gap + 2;
            di += 2;
            break;
        }
        default:
        {
            /* transposition with inserted characters between */
            size_t count = 1 + engine() % 3;
            char a = rc();
            char b = rc();
            res.s1 += a;
            res.s1 += b;
            res.s2 += b;
            for (size_t j = 0; j < count; ++j)
                res.s2 += rc();
            res.s2 += a;
            res.ops.emplace_back(EditType::Transpose, si, di, si + 1, di + count + 1);
            for (size_t j = 1; j <= count; ++j)
                res.ops.emplace_back(EditType::Insert, si + 1, di + j);
            si += 2;
            di += count + 2;
            break;
        }
        }
    }

    res.ops.set_src_len(si);
    res.ops.set_dest_len(di);
    return res;
}
} // namespace

TEST_CASE("transpose editops")
{
    using rapidfuzz::EditType;

    SECTION("adjacent characters")
    {
        rapidfuzz::Editops ops;
        ops.set_src_len(4);
        ops.set_dest_len(4);
        ops.emplace_back(EditType::Transpose, 1, 1, 2, 2);

        std::string s1 = "abcd";
        std::string s2 = "acbd";
        REQUIRE(ops.apply<std::basic_string<char>>(s1, s2) == s2);
        REQUIRE(ops.inverse().apply<std::basic_string<char>>(s2, s1) == s1);
    }

    SECTION("comparison only uses the second position for Transpose")
    {
        rapidfuzz::EditOp a(EditType::Replace, 1, 2);
        rapidfuzz::EditOp b(EditType::Replace, 1, 2, 7, 8);
        REQUIRE(a == b);

        rapidfuzz::EditOp c(EditType::Transpose, 1, 2, 3, 4);
        rapidfuzz::EditOp d(EditType::Transpose, 1, 2, 3, 5);
        REQUIRE(c != d);
        REQUIRE(c == rapidfuzz::EditOp(EditType::Transpose, 1, 2, 3, 4));
    }

    SECTION("a transposition applied without the deletes between the characters exchanges them in place")
    {
        rapidfuzz::Editops ops;
        ops.set_src_len(4);
        ops.set_dest_len(2);
        ops.emplace_back(EditType::Transpose, 0, 0, 3, 1);
        REQUIRE(ops.apply<std::basic_string<char>>("abcd", "dc") == "dbca");
    }

    SECTION("other operations between the transposed characters are applied independently")
    {
        rapidfuzz::Editops ops;
        ops.set_src_len(4);
        ops.set_dest_len(4);
        ops.emplace_back(EditType::Transpose, 0, 0, 3, 3);
        ops.emplace_back(EditType::Replace, 1, 1);
        ops.emplace_back(EditType::Delete, 2, 2);
        REQUIRE(ops.apply<std::basic_string<char>>("abcd", "dXba") == "dXa");
        /* opcodes can only describe transpositions with deleted / inserted characters between them */
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(ops), std::invalid_argument);
    }

    SECTION("invalid transpositions")
    {
        std::string s1 = "abcd";
        std::string s2 = "abcd";

        rapidfuzz::Editops outside;
        outside.emplace_back(EditType::Transpose, 2, 2, 4, 4);
        REQUIRE_THROWS_AS(outside.apply<std::basic_string<char>>(s1, s2), std::out_of_range);

        rapidfuzz::Editops reversed;
        reversed.emplace_back(EditType::Transpose, 2, 2, 1, 1);
        REQUIRE_THROWS_AS(reversed.apply<std::basic_string<char>>(s1, s2), std::out_of_range);

        rapidfuzz::Editops overlapping;
        overlapping.emplace_back(EditType::Transpose, 0, 0, 2, 2);
        overlapping.emplace_back(EditType::Transpose, 1, 1, 3, 3);
        REQUIRE_THROWS_AS(overlapping.apply<std::basic_string<char>>(s1, s2), std::invalid_argument);

        /* the opcode of a transposition contains the characters between the transposed ones */
        rapidfuzz::Editops incomplete;
        incomplete.set_src_len(4);
        incomplete.set_dest_len(2);
        incomplete.emplace_back(EditType::Transpose, 0, 0, 3, 1);
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(incomplete), std::invalid_argument);

        rapidfuzz::Editops huge(3, rapidfuzz::EditOp(EditType::Insert, 0, 0));
        huge[1].dest_pos = 1;
        huge[2] = rapidfuzz::EditOp(EditType::Transpose, 0, 2, SIZE_MAX, 3);
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(huge), std::invalid_argument);

        rapidfuzz::Editops wide;
        for (size_t i = 0; i < 3; ++i)
            wide.emplace_back(EditType::Insert, 0, i);
        wide.emplace_back(EditType::Transpose, 0, 3, SIZE_MAX, 4);
        REQUIRE_THROWS_WITH(rapidfuzz::Opcodes(wide), "transpose operation without its deletes / inserts");
        REQUIRE_THROWS_WITH(rapidfuzz::Opcodes(wide.inverse()),
                            "transpose operation without its deletes / inserts");
    }

    SECTION("random alignments with transpositions")
    {
        std::mt19937 engine(42);
        for (int iter = 0; iter < 5000; ++iter) {
            Alignment al = random_alignment(engine);
            INFO("s1 = " << al.s1 << ", s2 = " << al.s2);

            REQUIRE(al.ops.apply<std::basic_string<char>>(al.s1, al.s2) == al.s2);

            /* inverse */
            auto inv = al.ops.inverse();
            REQUIRE(inv.apply<std::basic_string<char>>(al.s2, al.s1) == al.s1);
            REQUIRE(inv.inverse() == al.ops);

            /* opcodes */
            rapidfuzz::Opcodes opcodes(al.ops);
            REQUIRE(opcodes.apply<std::basic_string<char>>(al.s1, al.s2) == al.s2);
            REQUIRE(rapidfuzz::Editops(opcodes) == al.ops);

            /* every subset of the operations can be applied first, with the remaining operations
             * completing the transformation. The inserted / deleted characters between transposed
             * characters shift the second position of the transposition. */
            size_t n = al.ops.size();
            if (n > 10) continue;
            for (size_t mask = 0; mask < (size_t(1) << n); ++mask) {
                rapidfuzz::Editops subsequence;
                subsequence.set_src_len(al.ops.get_src_len());
                subsequence.set_dest_len(al.ops.get_dest_len());
                for (size_t i = 0; i < n; ++i)
                    if (mask & (size_t(1) << i)) subsequence.push_back(al.ops[i]);

                std::string mid = subsequence.apply<std::basic_string<char>>(al.s1, al.s2);
                auto rest = al.ops.remove_subsequence(subsequence);
                INFO("mask = " << mask << ", mid = " << mid);
                REQUIRE(rest.get_src_len() == mid.size());
                REQUIRE(rest.apply<std::basic_string<char>>(mid, al.s2) == al.s2);
            }
        }
    }
}

/* containers with contiguous storage are converted to pointers, so algorithms can compare multiple
 * characters at once */
TEST_CASE("make_range converts contiguous containers to (const) pointers")
{
    using rapidfuzz::detail::make_range;
    using rapidfuzz::detail::Range;

    std::string str = "abc";
    const std::string cstr = "abc";
    std::vector<uint16_t> vec = {1, 2, 3};
    const std::vector<uint32_t> cvec = {1, 2, 3};
    std::array<char, 3> arr = {{'a', 'b', 'c'}};
    std::vector<bool> vbool = {true, false};
    std::deque<char> deq = {'a', 'b'};
    std::list<char> lst = {'a', 'b'};

    static_assert(std::is_pointer<decltype(make_range(str).begin())>::value, "string");
    static_assert(std::is_same<decltype(make_range(cstr)), Range<const unsigned char*>>::value,
                  "const string");
    static_assert(std::is_same<decltype(make_range(vec)), Range<const uint16_t*>>::value, "vector");
    static_assert(std::is_same<decltype(make_range(cvec)), Range<const uint32_t*>>::value, "const vector");
    static_assert(std::is_same<decltype(make_range(arr)), Range<const unsigned char*>>::value, "array");
    /* raw pointers are always const, so T* and const T* share one instantiation of the algorithms */
    static_assert(
        std::is_same<decltype(make_range(vec.data(), vec.data() + 3)), Range<const uint16_t*>>::value,
        "pointers");
    {
        /* a Range of a mutable pointer must not exist (static_assert in Range) */
        Range<const uint16_t*> const_range(vec.data(), vec.data() + 3);
        static_assert(std::is_same<decltype(make_range(const_range)), Range<const uint16_t*>>::value,
                      "range of pointers");
#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
        /* CTAD always yields a range of const pointers */
        Range ctad(vec.data(), vec.data() + 3);
        static_assert(std::is_same<decltype(ctad), Range<const uint16_t*>>::value, "CTAD");
#endif
    }
    /* no contiguous storage */
    static_assert(std::is_same<decltype(make_range(vbool)), Range<std::vector<bool>::iterator>>::value,
                  "vector<bool>");
    /* plain char is always viewed as unsigned char, since it is treated as a value in [0, 255] */
    static_assert(
        std::is_same<decltype(make_range(deq)),
                     Range<rapidfuzz::detail::UnsignedCharIterator<std::deque<char>::iterator>>>::value,
        "deque");
    static_assert(
        std::is_same<decltype(make_range(lst)),
                     Range<rapidfuzz::detail::UnsignedCharIterator<std::list<char>::iterator>>>::value,
        "list");

    auto range = make_range(str);
    REQUIRE(range.size() == 3);
    REQUIRE(reinterpret_cast<const char*>(range.begin()) == str.data());
    REQUIRE(reinterpret_cast<const char*>(range.end()) == str.data() + 3);

    /* bytes >= 0x80 are not negative */
    std::string high = "\xe9";
    REQUIRE(make_range(high)[0] == 0xe9);
    REQUIRE(make_range(high).front() == 0xe9);
    std::list<char> high_list = {'\xe9'};
    REQUIRE(*make_range(high_list).begin() == 0xe9);

    /* empty containers */
    std::vector<char> empty;
    REQUIRE(make_range(empty).empty());
    std::string empty_str;
    REQUIRE(make_range(empty_str).empty());

#if defined(__cpp_lib_concepts) && defined(__cpp_concepts)
    /* C++20 can convert iterators of contiguous containers */
    static_assert(std::is_same<decltype(make_range(vec.begin(), vec.end())), Range<const uint16_t*>>::value,
                  "vector iterators");
    static_assert(
        std::is_same<decltype(make_range(cstr.begin(), cstr.end())), Range<const unsigned char*>>::value,
        "string iterators");
    static_assert(
        std::is_same<decltype(make_range(deq.begin(), deq.end())),
                     Range<rapidfuzz::detail::UnsignedCharIterator<std::deque<char>::iterator>>>::value,
        "deque iterators");
    REQUIRE(make_range(vec.begin(), vec.end()).begin() == vec.data());
    REQUIRE(make_range(vec.end(), vec.end()).empty());
#endif
}

TEST_CASE("copying hashmaps")
{
    using rapidfuzz::detail::HybridGrowingHashmap;

    HybridGrowingHashmap<uint32_t, int> map;
    map[static_cast<uint32_t>('x')] = 1;

    HybridGrowingHashmap<uint32_t, int> copy = map;
    REQUIRE(copy.get(static_cast<uint32_t>('x')) == 1);
    REQUIRE(copy.get(static_cast<uint32_t>(1000)) == 0);

    copy[static_cast<uint32_t>(1000)] = 2;
    map = copy;
    REQUIRE(map.get(static_cast<uint32_t>(1000)) == 2);
}

#if defined(__cpp_lib_ranges) && __cplusplus >= 202002L
/*
 * The iterators of views::transform with a function returning by value can be decremented, but are tagged as
 * input iterators. std::advance and std::prev do not go backwards for them, which left the end of a Range
 * unchanged by remove_suffix, while its size shrank.
 */
TEST_CASE("ranges over transform views can remove a suffix")
{
    const std::string text = "kowboys";
    auto view = text | std::views::transform([](char c) { return c; });
    static_assert(std::is_same<std::iterator_traits<decltype(view.begin())>::iterator_category,
                               std::input_iterator_tag>::value,
                  "the view has to be tagged as input iterator");

    auto range = rapidfuzz::detail::make_range(view.begin(), view.end());
    range.remove_suffix(3);
    REQUIRE(range.size() == 4);
    REQUIRE(std::distance(range.begin(), range.end()) == 4);
    REQUIRE(range.back() == 'b');
}

TEST_CASE("distances of transform views match the distances of the strings")
{
    auto lower = [](char c) { return static_cast<char>(c | 0x20); };
    const std::string s1 = "KOWBOYS";
    const std::string s2 = "DALLASCOWBOYS";
    auto v1 = s1 | std::views::transform(lower);
    auto v2 = s2 | std::views::transform(lower);

    REQUIRE(rapidfuzz::levenshtein_distance(v1, v2) == 7);
    REQUIRE(rapidfuzz::osa_distance(v1, v2) == 7);
    REQUIRE(rapidfuzz::indel_distance(v1, v2) == 8);
    REQUIRE(rapidfuzz::lcs_seq_distance(v1, v2) == 7);
    REQUIRE(rapidfuzz::levenshtein_distance(v1.begin(), v1.end(), v2.begin(), v2.end()) == 7);
}

TEST_CASE("distances of filtered transform views match the distances of the strings")
{
    auto alnum = [](char c) { return c != '-' && c != ' '; };
    auto lower = [](char c) { return static_cast<char>(c | 0x20); };
    const std::string s1 = "KOW-BOYS";
    const std::string s2 = "DALLAS COW-BOYS";
    auto v1 = s1 | std::views::filter(alnum) | std::views::transform(lower);
    auto v2 = s2 | std::views::filter(alnum) | std::views::transform(lower);

    REQUIRE(rapidfuzz::levenshtein_distance(v1.begin(), v1.end(), v2.begin(), v2.end()) == 7);
    REQUIRE(rapidfuzz::osa_distance(v1.begin(), v1.end(), v2.begin(), v2.end()) == 7);
    REQUIRE(rapidfuzz::indel_distance(v1.begin(), v1.end(), v2.begin(), v2.end()) == 8);
}
#endif

/* random access iterator, where operator* returns a reference, but operator[] returns a value */
struct ValueSubscriptIterator {
    using iterator_category = std::random_access_iterator_tag;
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using pointer = const int*;
    using reference = const int&;

    const int* p;

    reference operator*() const
    {
        return *p;
    }
    int operator[](difference_type n) const
    {
        return p[n];
    }
    ValueSubscriptIterator& operator++()
    {
        ++p;
        return *this;
    }
    ValueSubscriptIterator operator++(int)
    {
        ValueSubscriptIterator tmp = *this;
        ++p;
        return tmp;
    }
    ValueSubscriptIterator& operator--()
    {
        --p;
        return *this;
    }
    ValueSubscriptIterator operator--(int)
    {
        ValueSubscriptIterator tmp = *this;
        --p;
        return tmp;
    }
    ValueSubscriptIterator& operator+=(difference_type n)
    {
        p += n;
        return *this;
    }
    ValueSubscriptIterator& operator-=(difference_type n)
    {
        p -= n;
        return *this;
    }
    friend ValueSubscriptIterator operator+(ValueSubscriptIterator a, difference_type n)
    {
        return a += n;
    }
    friend ValueSubscriptIterator operator+(difference_type n, ValueSubscriptIterator a)
    {
        return a += n;
    }
    friend ValueSubscriptIterator operator-(ValueSubscriptIterator a, difference_type n)
    {
        return a -= n;
    }
    friend difference_type operator-(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p - b.p;
    }
    friend bool operator==(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p == b.p;
    }
    friend bool operator!=(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p != b.p;
    }
    friend bool operator<(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p < b.p;
    }
    friend bool operator>(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p > b.p;
    }
    friend bool operator<=(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p <= b.p;
    }
    friend bool operator>=(ValueSubscriptIterator a, ValueSubscriptIterator b)
    {
        return a.p >= b.p;
    }
};

TEST_CASE("range elements are returned by value")
{
    using Range = rapidfuzz::detail::Range<ValueSubscriptIterator>;
    static_assert(std::is_same<decltype(std::declval<Range>()[0]), int>::value, "operator[]");
    static_assert(std::is_same<decltype(std::declval<Range>().back()), int>::value, "back");
    /* a reference is only returned, when the iterator returns one */
    static_assert(std::is_same<decltype(std::declval<Range>().front()), const int&>::value, "front");
    static_assert(
        std::is_same<decltype(std::declval<rapidfuzz::detail::Range<const int*>>()[0]), const int&>::value,
        "pointer operator[]");
    static_assert(std::is_same<decltype(std::declval<rapidfuzz::detail::Range<const int*>>().back()),
                               const int&>::value,
                  "pointer back");

    const std::vector<int> s1 = {'x', 'a', 'a', 'a', 'a', 'x'};
    const std::vector<int> s2 = {'y', 'a', 'a', 'a', 'a', 'y'};
    auto editops = rapidfuzz::levenshtein_editops(
        ValueSubscriptIterator{s1.data()}, ValueSubscriptIterator{s1.data() + s1.size()},
        ValueSubscriptIterator{s2.data()}, ValueSubscriptIterator{s2.data() + s2.size()});
    REQUIRE(editops.size() == 2);
}

/* random access iterator over chars: its value_type is char, but `*iter` returns a proxy object */
struct CharProxyIter {
    struct Proxy {
        const char* ptr;

        operator char() const
        {
            return *ptr;
        }
    };

    using iterator_category = std::random_access_iterator_tag;
    using value_type = char;
    using difference_type = ptrdiff_t;
    using pointer = void;
    using reference = Proxy;

    Proxy operator*() const
    {
        return {ptr};
    }
    Proxy operator[](ptrdiff_t n) const
    {
        return {ptr + n};
    }
    CharProxyIter& operator+=(ptrdiff_t n)
    {
        ptr += n;
        return *this;
    }
    CharProxyIter& operator-=(ptrdiff_t n)
    {
        return *this += -n;
    }
    CharProxyIter& operator++()
    {
        return *this += 1;
    }
    CharProxyIter& operator--()
    {
        return *this -= 1;
    }
    CharProxyIter operator++(int)
    {
        return {ptr++};
    }
    ptrdiff_t operator-(const CharProxyIter& other) const
    {
        return ptr - other.ptr;
    }
    bool operator==(const CharProxyIter& other) const
    {
        return ptr == other.ptr;
    }
    bool operator!=(const CharProxyIter& other) const
    {
        return ptr != other.ptr;
    }

    const char* ptr;
};

TEST_CASE("proxy iterators do not read past the pattern rows")
{
    const std::string s1 = "x\xe4" + std::string(1022, 'x');
    const std::string s2(1024, '\xe4');
    CharProxyIter first1 = {s1.data()}, last1 = {s1.data() + s1.size()};
    CharProxyIter first2 = {s2.data()}, last2 = {s2.data() + s2.size()};

    REQUIRE(rapidfuzz::indel_distance(first1, last1, first2, last2) == 2046);
    REQUIRE(rapidfuzz::indel_editops(first1, last1, first2, last2) == rapidfuzz::indel_editops(s1, s2));
    REQUIRE(rapidfuzz::levenshtein_distance(first1, last1, first2, last2) == 1023);
    REQUIRE(rapidfuzz::osa_distance(first1, last1, first2, last2) == 1023);
    REQUIRE(rapidfuzz::damerau_levenshtein_distance(first1, last1, first2, last2) == 1023);

#ifdef RAPIDFUZZ_SIMD
    rapidfuzz::experimental::MultiLevenshteinLong scorer(1);
    scorer.insert(first1, last1);
    std::vector<size_t> results(scorer.result_count());
    scorer.distance(results.data(), results.size(), first2, last2);
    REQUIRE(results[0] == 1023);
#endif
}

TEST_CASE("arrays are never read past their end")
{
    const uint8_t a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t b[8] = {1, 2, 3, 4, 5, 6, 7, 9};
    REQUIRE(rapidfuzz::detail::to_end(a) == a + 8);
    REQUIRE(rapidfuzz::hamming_distance(a, b) == 1);
    REQUIRE(rapidfuzz::levenshtein_distance(a, b) == 1);

    /* only arrays of the types of string literals end at the first zero */
    const uint8_t bytes[4] = {1, 0, 2, 3};
    REQUIRE(rapidfuzz::detail::to_end(bytes) == bytes + 4);
    const char name[8] = {'a', 'b', 'c', 0, 'x', 'y', 'z', 'w'};
    REQUIRE(rapidfuzz::detail::to_end(name) == name + 3);
    const char full[4] = {'a', 'b', 'c', 'd'};
    REQUIRE(rapidfuzz::detail::to_end(full) == full + 4);
    const int ints[4] = {1, 0, 2, 3};
    REQUIRE(rapidfuzz::detail::to_end(ints) == ints + 4);
    REQUIRE(rapidfuzz::levenshtein_distance("abc", "abd") == 1);
}
