/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#include "../rapidfuzz_reference/OSA.hpp"
#include "fuzzing.hpp"
#include <rapidfuzz/distance.hpp>
#include <stdexcept>
#include <string>

static void fail(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2, const char* msg)
{
    print_seq("s1", s1);
    print_seq("s2", s2);
    throw std::logic_error(std::string("osa_editops failed: ") + msg);
}

static void validate_editops(const rapidfuzz::Editops& ops, const std::vector<uint8_t>& s1,
                             const std::vector<uint8_t>& s2, size_t reference_dist)
{
    /* every edit operation (including a transposition) costs 1 */
    if (ops.size() != reference_dist) fail(s1, s2, "wrong number of edits");
    if (ops.get_src_len() != s1.size() || ops.get_dest_len() != s2.size()) fail(s1, s2, "wrong lengths");

    for (size_t i = 0; i < ops.size(); ++i) {
        if (i > 0 && (ops[i - 1].src_pos > ops[i].src_pos || ops[i - 1].dest_pos > ops[i].dest_pos))
            fail(s1, s2, "editops are not sorted");

        /* OSA only transposes adjacent characters */
        if (ops[i].type == rapidfuzz::EditType::Transpose &&
            (ops[i].src_pos2 != ops[i].src_pos + 1 || ops[i].dest_pos2 != ops[i].dest_pos + 1))
            fail(s1, s2, "transposition of characters that are not adjacent");
    }

    if (s2 != rapidfuzz::editops_apply_vec<uint8_t>(ops, s1, s2)) fail(s1, s2, "editops_apply");

    /* the inverse describes how to get back */
    if (s1 != rapidfuzz::editops_apply_vec<uint8_t>(ops.inverse(), s2, s1)) fail(s1, s2, "inverse");

    rapidfuzz::Opcodes opcodes(ops);
    if (s2 != rapidfuzz::opcodes_apply_vec<uint8_t>(opcodes, s1, s2)) fail(s1, s2, "opcodes_apply");
    if (rapidfuzz::Editops(opcodes) != ops) fail(s1, s2, "opcodes round trip");
}

static void validate_editops(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
    size_t reference_dist = rapidfuzz_reference::osa_distance(s1, s2);

    validate_editops(rapidfuzz::osa_editops(s1, s2), s1, s2, reference_dist);
    /* score_hint is only a hint, so it has to work when it is wrong in either direction */
    for (size_t hint : {size_t(0), reference_dist, reference_dist + 17, size_t(64)})
        validate_editops(rapidfuzz::osa_editops(s1, s2, hint), s1, s2, reference_dist);

    /* the matrix based alignment and the split of hirschbergs algorithm are used for shorter strings */
    rapidfuzz::Editops ops;
    rapidfuzz::detail::osa_align(ops, rapidfuzz::detail::make_range(s1), rapidfuzz::detail::make_range(s2));
    ops.set_src_len(s1.size());
    ops.set_dest_len(s2.size());
    validate_editops(ops, s1, s2, reference_dist);

    if (s1.size() > 1 && s2.size() > 1) {
        for (size_t max : {std::numeric_limits<size_t>::max(), reference_dist, reference_dist + 17}) {
            auto hpos = rapidfuzz::detail::osa_find_hirschberg_pos(rapidfuzz::detail::make_range(s1),
                                                                   rapidfuzz::detail::make_range(s2), max);
            if (hpos.left_score + hpos.right_score + (hpos.transpose ? 1 : 0) != reference_dist)
                fail(s1, s2, "osa_find_hirschberg_pos");
        }
    }
}

/* validates the raw pair and small alphabet versions of it (many repeated characters and transpositions) */
static void validate_all_alphabets(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& s2)
{
    validate_editops(s1, s2);
    for (uint8_t alphabet : {2, 3, 5})
        validate_editops(reduce_alphabet(s1, alphabet), reduce_alphabet(s2, alphabet));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::vector<uint8_t> s1, s2;
    if (!extract_strings(data, size, s1, s2)) return 0;

    /* independent strings */
    validate_all_alphabets(s1, s2);

    /* similar strings, so transpositions with intermediate edits are common */
    validate_all_alphabets(s1, apply_edits(s1, s2));

    /* few edits, mostly transpositions */
    validate_all_alphabets(s1, apply_few_edits(s1, s2));

    /* longer sequences, so the divide and conquer has multiple levels */
    for (unsigned int i = 2; i < 7; ++i) {
        std::vector<uint8_t> s1_ = vec_multiply(s1, pow<size_t>(2, i));
        std::vector<uint8_t> s2_ = vec_multiply(apply_edits(s1, s2), pow<size_t>(2, i));

        if (s1_.size() > 2600 || s2_.size() > 2600) break;
        validate_editops(s1_, s2_);
    }

    return 0;
}
