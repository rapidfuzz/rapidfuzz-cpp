#include "rapidfuzz/details/Range.hpp"

#if CATCH2_VERSION == 2
#    include <catch2/catch.hpp>
#else
#    include <catch2/catch_approx.hpp>
#    include <catch2/catch_test_macros.hpp>
#endif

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
