#include "rapidfuzz/details/Range.hpp"

#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_approx.hpp>
#    include <catch2/catch_test_macros.hpp>
#endif

#include <cstdint>
#include <random>
#include <rapidfuzz/details/common.hpp>
#include <rapidfuzz/distance.hpp>
#include <stdexcept>
#include <string>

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
        REQUIRE(rapidfuzz::editops_apply_str<char>(ops, s1, s2) == "babababa");
        REQUIRE(rapidfuzz::editops_apply_vec<uint32_t>(ops, s1, s2).size() == 8);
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
        REQUIRE(rapidfuzz::opcodes_apply_str<char>(ops, s1, s2) == "ababababab");
        REQUIRE(rapidfuzz::opcodes_apply_vec<uint32_t>(ops, s1, s2).size() == 10);
    }

    /* positions outside of the passed strings */
    {
        std::string s1 = "a";
        std::string s2 = "b";

        rapidfuzz::Editops insert_ops;
        insert_ops.set_src_len(0);
        insert_ops.set_dest_len(10);
        insert_ops.emplace_back(EditType::Insert, 0, 5);
        REQUIRE_THROWS_AS(rapidfuzz::editops_apply_str<char>(insert_ops, s1, s2), std::out_of_range);

        rapidfuzz::Editops replace_ops;
        replace_ops.set_src_len(100);
        replace_ops.set_dest_len(100);
        replace_ops.emplace_back(EditType::Replace, 50, 0);
        REQUIRE_THROWS_AS(rapidfuzz::editops_apply_vec<uint32_t>(replace_ops, s1, s2), std::out_of_range);

        rapidfuzz::Opcodes equal_ops;
        equal_ops.set_src_len(100);
        equal_ops.set_dest_len(100);
        equal_ops.emplace_back(EditType::None, 0, 100, 0, 100);
        REQUIRE_THROWS_AS(rapidfuzz::opcodes_apply_str<char>(equal_ops, s1, s2), std::out_of_range);

        rapidfuzz::Opcodes insert_opcodes;
        insert_opcodes.set_src_len(0);
        insert_opcodes.set_dest_len(100);
        insert_opcodes.emplace_back(EditType::Insert, 0, 0, 0, 100);
        REQUIRE_THROWS_AS(rapidfuzz::opcodes_apply_vec<uint32_t>(insert_opcodes, s1, s2), std::out_of_range);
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
        case 0: {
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
        case 4: {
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
        default: {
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
        REQUIRE(rapidfuzz::editops_apply_str<char>(ops, s1, s2) == s2);
        REQUIRE(rapidfuzz::editops_apply_str<char>(ops.inverse(), s2, s1) == s1);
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
        REQUIRE(rapidfuzz::editops_apply_str<char>(ops, "abcd", "dc") == "dbca");
    }

    SECTION("other operations between the transposed characters are applied independently")
    {
        rapidfuzz::Editops ops;
        ops.set_src_len(4);
        ops.set_dest_len(4);
        ops.emplace_back(EditType::Transpose, 0, 0, 3, 3);
        ops.emplace_back(EditType::Replace, 1, 1);
        ops.emplace_back(EditType::Delete, 2, 2);
        REQUIRE(rapidfuzz::editops_apply_str<char>(ops, "abcd", "dXba") == "dXa");
        /* opcodes can only describe transpositions with deleted / inserted characters between them */
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(ops), std::invalid_argument);
    }

    SECTION("invalid transpositions")
    {
        std::string s1 = "abcd";
        std::string s2 = "abcd";

        rapidfuzz::Editops outside;
        outside.emplace_back(EditType::Transpose, 2, 2, 4, 4);
        REQUIRE_THROWS_AS(rapidfuzz::editops_apply_str<char>(outside, s1, s2), std::out_of_range);

        rapidfuzz::Editops reversed;
        reversed.emplace_back(EditType::Transpose, 2, 2, 1, 1);
        REQUIRE_THROWS_AS(rapidfuzz::editops_apply_str<char>(reversed, s1, s2), std::out_of_range);

        rapidfuzz::Editops overlapping;
        overlapping.emplace_back(EditType::Transpose, 0, 0, 2, 2);
        overlapping.emplace_back(EditType::Transpose, 1, 1, 3, 3);
        REQUIRE_THROWS_AS(rapidfuzz::editops_apply_str<char>(overlapping, s1, s2), std::invalid_argument);

        /* the opcode of a transposition contains the characters between the transposed ones */
        rapidfuzz::Editops incomplete;
        incomplete.set_src_len(4);
        incomplete.set_dest_len(2);
        incomplete.emplace_back(EditType::Transpose, 0, 0, 3, 1);
        REQUIRE_THROWS_AS(rapidfuzz::Opcodes(incomplete), std::invalid_argument);
    }

    SECTION("random alignments with transpositions")
    {
        std::mt19937 engine(42);
        for (int iter = 0; iter < 5000; ++iter) {
            Alignment al = random_alignment(engine);
            INFO("s1 = " << al.s1 << ", s2 = " << al.s2);

            REQUIRE(rapidfuzz::editops_apply_str<char>(al.ops, al.s1, al.s2) == al.s2);

            /* inverse */
            auto inv = al.ops.inverse();
            REQUIRE(rapidfuzz::editops_apply_str<char>(inv, al.s2, al.s1) == al.s1);
            REQUIRE(inv.inverse() == al.ops);

            /* opcodes */
            rapidfuzz::Opcodes opcodes(al.ops);
            REQUIRE(rapidfuzz::opcodes_apply_str<char>(opcodes, al.s1, al.s2) == al.s2);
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

                std::string mid = rapidfuzz::editops_apply_str<char>(subsequence, al.s1, al.s2);
                auto rest = al.ops.remove_subsequence(subsequence);
                INFO("mask = " << mask << ", mid = " << mid);
                REQUIRE(rapidfuzz::editops_apply_str<char>(rest, mid, al.s2) == al.s2);
            }
        }
    }
}
