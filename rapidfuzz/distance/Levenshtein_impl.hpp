/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#include "rapidfuzz/details/GrowingHashmap.hpp"
#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/distance.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/type_traits.hpp"
#include "rapidfuzz/distance/Indel.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <sys/types.h>

namespace rapidfuzz {
namespace detail {

struct LevenshteinRow {
    uint64_t VP;
    uint64_t VN;

    LevenshteinRow() : VP(~UINT64_C(0)), VN(0)
    {}

    LevenshteinRow(uint64_t VP_, uint64_t VN_) : VP(VP_), VN(VN_)
    {}
};

template <bool RecordMatrix, bool RecordBitRow>
struct LevenshteinResult;

template <>
struct LevenshteinResult<true, false> {
    ShiftedBitMatrix<uint64_t> VP;
    ShiftedBitMatrix<uint64_t> VN;

    size_t dist;
};

template <>
struct LevenshteinResult<false, true> {
    size_t first_block;
    size_t last_block;
    size_t prev_score;
    std::vector<LevenshteinRow> vecs;

    size_t dist;
};

template <>
struct LevenshteinResult<false, false> {
    size_t dist;
};

template <bool RecordMatrix, bool RecordBitRow>
LevenshteinResult<true, false>& getMatrixRef(LevenshteinResult<RecordMatrix, RecordBitRow>& res)
{
#if RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE
    return res;
#else
    // this is a hack since the compiler doesn't know early enough that
    // this is never called when the types differ.
    // On C++17 this properly uses if constexpr
    assert(RecordMatrix);
    return reinterpret_cast<LevenshteinResult<true, false>&>(res);
#endif
}

template <bool RecordMatrix, bool RecordBitRow>
LevenshteinResult<false, true>& getBitRowRef(LevenshteinResult<RecordMatrix, RecordBitRow>& res)
{
#if RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE
    return res;
#else
    // this is a hack since the compiler doesn't know early enough that
    // this is never called when the types differ.
    // On C++17 this properly uses if constexpr
    assert(RecordBitRow);
    return reinterpret_cast<LevenshteinResult<false, true>&>(res);
#endif
}

static inline void levenshtein_check_weights(size_t len1, size_t len2, LevenshteinWeightTable weights)
{
    constexpr size_t limit = std::numeric_limits<size_t>::max() / 4;
    if (weights.insert_cost > limit || weights.delete_cost > limit || weights.replace_cost > limit)
        throw std::overflow_error("weights are too large");

    size_t weight_sum = weights.insert_cost + weights.delete_cost + weights.replace_cost;
    size_t len_sum = checked_add(len1, len2, 1);
    if (weight_sum != 0 && len_sum > limit / weight_sum)
        throw std::overflow_error("weights are too large for the length of the strings");
}

/*
 * When replace_cost >= insert_cost + delete_cost a substitution can always be replaced by a
 * deletion + insertion, so the distance only depends on the length of the LCS:
 *   dist = delete_cost * (len1 - lcs) + insert_cost * (len2 - lcs)
 */
static inline size_t levenshtein_no_replace_lcs_cutoff(size_t len1, size_t len2,
                                                       LevenshteinWeightTable weights, size_t score_cutoff)
{
    size_t max_dist = len1 * weights.delete_cost + len2 * weights.insert_cost;
    /* dist = max_dist - lcs * (insert_cost + delete_cost) <= score_cutoff */
    return (max_dist > score_cutoff)
               ? ceil_div(max_dist - score_cutoff, weights.insert_cost + weights.delete_cost)
               : 0;
}

static inline size_t levenshtein_no_replace_dist(size_t len1, size_t len2, size_t lcs_sim,
                                                 LevenshteinWeightTable weights, size_t score_cutoff)
{
    size_t dist = len1 * weights.delete_cost + len2 * weights.insert_cost -
                  lcs_sim * (weights.insert_cost + weights.delete_cost);
    return (dist <= score_cutoff) ? dist : score_cutoff + 1;
}

/**
 * @brief calculates the maximum possible Levenshtein distance based on
 * string lengths and weights
 */
static inline size_t levenshtein_maximum(size_t len1, size_t len2, LevenshteinWeightTable weights)
{
    levenshtein_check_weights(len1, len2, weights);
    size_t max_dist = len1 * weights.delete_cost + len2 * weights.insert_cost;

    if (len1 >= len2)
        max_dist = std::min(max_dist, len2 * weights.replace_cost + (len1 - len2) * weights.delete_cost);
    else
        max_dist = std::min(max_dist, len1 * weights.replace_cost + (len2 - len1) * weights.insert_cost);

    return max_dist;
}

/**
 * @brief calculates the minimal possible Levenshtein distance based on
 * string lengths and weights
 */
template <typename InputIt1, typename InputIt2>
size_t levenshtein_min_distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                LevenshteinWeightTable weights)
{
    if (s1.size() > s2.size())
        return (s1.size() - s2.size()) * weights.delete_cost;
    else
        return (s2.size() - s1.size()) * weights.insert_cost;
}

/**
 * Wagner-Fischer restricted to the diagonals (i - j) that can still lead to a distance <= max.
 * Reaching diagonal +t requires >= t deletions and t - (n - m) insertions, diagonal -t requires
 * >= t insertions and t + (n - m) deletions, which bounds the band depending on max.
 */
template <typename InputIt1, typename InputIt2>
size_t generalized_levenshtein_wagner_fischer(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                              LevenshteinWeightTable weights, size_t max)
{
    const size_t len1 = s1.size();
    const size_t len2 = s2.size();
    const size_t ins = weights.insert_cost;
    const size_t del = weights.delete_cost;
    const size_t rep = weights.replace_cost;

    /* the distance can never exceed the maximum, which keeps the calculations below from overflowing */
    max = std::min(max, levenshtein_maximum(len1, len2, weights));
    if (levenshtein_min_distance(s1, s2, weights) > max) return max + 1;

    /* maximum number of diagonals above/below the main diagonal that are relevant */
    size_t band_up = len1;
    size_t band_down = len2;
    if (ins + del != 0) {
        size_t up;
        size_t down;
        if (len1 >= len2) {
            up = (max + (len1 - len2) * ins) / (ins + del);
            down = (max - (len1 - len2) * del) / (ins + del);
        }
        else {
            up = (max - (len2 - len1) * ins) / (ins + del);
            down = (max + (len2 - len1) * del) / (ins + del);
        }
        band_up = std::min(band_up, up);
        band_down = std::min(band_down, down);
    }

    /* cells outside of the band are treated as unreachable */
    const size_t inf = std::numeric_limits<size_t>::max() / 4;
    std::vector<size_t> cache(len1 + 1, inf);
    for (size_t i = 0; i <= std::min(len1, band_up); ++i)
        cache[i] = i * del;

    auto iter_s1_first = s1.begin();
    size_t first_col = 1;
    size_t row = 0;
    for (const auto& ch2 : s2) {
        ++row;
        size_t lo = (row > band_down) ? row - band_down : 0;
        size_t hi = std::min(len1, row + band_up);

        size_t diag;
        size_t left;
        size_t i = lo;
        if (lo == 0) {
            diag = cache[0];
            cache[0] += ins;
            left = cache[0];
            i = 1;
        }
        else {
            diag = cache[lo - 1];
            left = inf;
        }

        if (i > hi) continue;
        std::advance(iter_s1_first, static_cast<ptrdiff_t>(i - first_col));
        first_col = i;

        auto it1 = iter_s1_first;
        for (; i <= hi; ++i, ++it1) {
            size_t up = cache[i];
            size_t cur = diag;
            if (!char_equal(*it1, ch2)) cur = std::min({left + del, up + ins, diag + rep});
            diag = up;
            cache[i] = cur;
            left = cur;
        }
    }

    size_t dist = cache.back();
    return (dist <= max) ? dist : max + 1;
}

template <typename InputIt1, typename InputIt2>
size_t generalized_levenshtein_distance(Range<InputIt1> s1, Range<InputIt2> s2,
                                        LevenshteinWeightTable weights, size_t max)
{
    size_t min_edits = levenshtein_min_distance(s1, s2, weights);
    if (min_edits > max) return max + 1;

    /* common affix does not effect Levenshtein distance */
    remove_common_affix(s1, s2);

    return generalized_levenshtein_wagner_fischer(s1, s2, weights, max);
}

/*
 * An encoded mbleven model table.
 *
 * Each 8-bit integer represents an edit sequence, with using two
 * bits for a single operation.
 *
 * Each Row of 8 integers represent all possible combinations
 * of edit sequences for a gived maximum edit distance and length
 * difference between the two strings, that is below the maximum
 * edit distance
 *
 *   01 = DELETE, 10 = INSERT, 11 = SUBSTITUTE
 *
 * For example, 3F -> 0b111111 means three substitutions
 */
static constexpr std::array<std::array<uint8_t, 7>, 9> levenshtein_mbleven2018_matrix = {{
    /* max edit distance 1 */
    {0x03}, /* len_diff 0 */
    {0x01}, /* len_diff 1 */
    /* max edit distance 2 */
    {0x0F, 0x09, 0x06}, /* len_diff 0 */
    {0x0D, 0x07},       /* len_diff 1 */
    {0x05},             /* len_diff 2 */
    /* max edit distance 3 */
    {0x3F, 0x27, 0x2D, 0x39, 0x36, 0x1E, 0x1B}, /* len_diff 0 */
    {0x3D, 0x37, 0x1F, 0x25, 0x19, 0x16},       /* len_diff 1 */
    {0x35, 0x1D, 0x17},                         /* len_diff 2 */
    {0x15},                                     /* len_diff 3 */
}};

template <typename InputIt1, typename InputIt2>
size_t levenshtein_mbleven2018(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
{
    size_t len1 = s1.size();
    size_t len2 = s2.size();
    assert(len1 > 0);
    assert(len2 > 0);
    assert(!char_equal(*s1.begin(), *s2.begin()));
    assert(!char_equal(s1.back(), s2.back()));

    if (len1 < len2) return levenshtein_mbleven2018(s2, s1, max);

    size_t len_diff = len1 - len2;

    if (max == 1) return max + static_cast<size_t>(len_diff == 1 || len1 != 1);

    size_t ops_index = (max + max * max) / 2 + len_diff - 1;
    auto& possible_ops = levenshtein_mbleven2018_matrix[ops_index];
    size_t dist = max + 1;

    for (uint8_t ops : possible_ops) {
        auto iter_s1 = s1.begin();
        auto iter_s2 = s2.begin();
        size_t cur_dist = 0;

        if (!ops) break;

        while (iter_s1 != s1.end() && iter_s2 != s2.end()) {
            if (!char_equal(*iter_s1, *iter_s2)) {
                cur_dist++;
                if (!ops) break;
                if (ops & 1) iter_s1++;
                if (ops & 2) iter_s2++;
#if defined(__GNUC__) && !defined(__clang__) && !defined(__ICC) && __GNUC__ < 10
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wconversion"
#endif
                ops >>= 2;
#if defined(__GNUC__) && !defined(__clang__) && !defined(__ICC) && __GNUC__ < 10
#    pragma GCC diagnostic pop
#endif
            }
            else {
                iter_s1++;
                iter_s2++;
            }
        }
        cur_dist += static_cast<size_t>(std::distance(iter_s1, s1.end()) + std::distance(iter_s2, s2.end()));
        dist = std::min(dist, cur_dist);
    }

    return (dist <= max) ? dist : max + 1;
}

/**
 * @brief Bitparallel implementation of the Levenshtein distance.
 *
 * This implementation requires the first string to have a length <= 64.
 * The algorithm used is described @cite hyrro_2002 and has a time complexity
 * of O(N). Comments and variable names in the implementation follow the
 * paper. This implementation is used internally when the strings are short enough
 *
 * @tparam CharT1 This is the char type of the first sentence
 * @tparam CharT2 This is the char type of the second sentence
 *
 * @param s1
 *   string to compare with s2 (for type info check Template parameters above)
 * @param s2
 *   string to compare with s1 (for type info check Template parameters above)
 *
 * @return returns the levenshtein distance between s1 and s2
 */
template <bool RecordMatrix, bool RecordBitRow, typename PM_Vec, typename InputIt2>
auto levenshtein_hyrroe2003(const PM_Vec& PM, size_t len1, const Range<InputIt2>& s2,
                            size_t max = std::numeric_limits<size_t>::max())
    -> LevenshteinResult<RecordMatrix, RecordBitRow>
{
    assert(len1 != 0);

    /* VP is set to 1^m. Shifting by bitwidth would be undefined behavior */
    uint64_t VP = ~UINT64_C(0);
    uint64_t VN = 0;

    LevenshteinResult<RecordMatrix, RecordBitRow> res;
    res.dist = len1;
    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getMatrixRef(res);
        res_.VP = ShiftedBitMatrix<uint64_t>(s2.size(), 1, ~UINT64_C(0));
        res_.VN = ShiftedBitMatrix<uint64_t>(s2.size(), 1, 0);
    }

    /* mask used when computing D[m,j] in the paper 10^(m-1) */
    uint64_t mask = UINT64_C(1) << (len1 - 1);

    /* Searching */
    auto iter_s2 = s2.begin();
    for (size_t i = 0; iter_s2 != s2.end(); ++iter_s2, ++i) {
        /* Step 1: Computing D0 */
        uint64_t PM_j = PM.get(0, *iter_s2);
        uint64_t X = PM_j;
        uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        res.dist += bool(HP & mask);
        res.dist -= bool(HN & mask);

        /* Step 4: Computing Vp and VN */
        HP = (HP << 1) | 1;
        HN = (HN << 1);

        VP = HN | ~(D0 | HP);
        VN = HP & D0;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getMatrixRef(res);
            res_.VP[i][0] = VP;
            res_.VN[i][0] = VN;
        }
    }

    if (res.dist > max) res.dist = max + 1;

    RAPIDFUZZ_IF_CONSTEXPR (RecordBitRow) {
        auto& res_ = getBitRowRef(res);
        res_.first_block = 0;
        res_.last_block = 0;
        res_.prev_score = s2.size();
        res_.vecs.emplace_back(VP, VN);
    }

    return res;
}

#ifdef RAPIDFUZZ_SIMD
template <typename VecType, typename InputIt, int _lto_hack = RAPIDFUZZ_LTO_HACK>
void levenshtein_hyrroe2003_simd(MutableRange<size_t> scores, const detail::BlockPatternMatchVector& block,
                                 const VecType* s1_lengths, const VecType* s1_masks, const Range<InputIt>& s2,
                                 size_t score_cutoff) noexcept
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t alignment = native_simd<VecType>::alignment;
    static constexpr size_t vec_width = native_simd<VecType>::size;
    static constexpr size_t vecs = native_simd<uint64_t>::size;
    assert(block.size() % vecs == 0);

    native_simd<VecType> zero(VecType(0));
    native_simd<VecType> one(1);
    size_t result_index = 0;

    for (size_t cur_vec = 0; cur_vec < block.size(); cur_vec += vecs) {
        /* VP is set to 1^m */
        native_simd<VecType> VP(static_cast<VecType>(-1));
        native_simd<VecType> VN(VecType(0));

        native_simd<VecType> currDist(s1_lengths + result_index);
        /* mask used when computing D[m,j] in the paper 10^(m-1) */
        native_simd<VecType> mask(s1_masks + result_index);

        for (const auto& ch : s2) {
            /* Step 1: Computing D0 */
            native_simd<VecType> X(block.get_row(cur_vec, ch));
            auto D0 = (((X & VP) + VP) ^ VP) | X | VN;

            /* Step 2: Computing HP and HN */
            auto HP = VN | ~(D0 | VP);
            auto HN = D0 & VP;

            /* Step 3: Computing the value D[m,j] */
            currDist += andnot(one, (HP & mask) == zero);
            currDist -= andnot(one, (HN & mask) == zero);

            /* Step 4: Computing Vp and VN */
            HP = (HP << 1) | one;
            HN = (HN << 1);

            VP = HN | ~(D0 | HP);
            VN = HP & D0;
        }

        alignas(alignment) std::array<VecType, vec_width> distances;
        currDist.store(distances.data());

        /* the counters store the distance modulo 2^bits. It lies in [min_dist, min_dist + len1] and len1
         * always fits into VecType, so it can be restored from min_dist. Empty strings are not handled by the
         * counters */
        for (size_t i = 0; i < vec_width; ++i) {
            size_t len1 = static_cast<size_t>(s1_lengths[result_index]);
            size_t min_dist = abs_diff(len1, s2.size());
            size_t score = len1 ? min_dist + static_cast<size_t>(static_cast<VecType>(
                                                 distances[i] - static_cast<VecType>(min_dist)))
                                : s2.size();
            scores[result_index] = (score <= score_cutoff) ? score : score_cutoff + 1;
            result_index++;
        }
    }
}

/**
 * @brief Hyyroe 2003 small band algorithm (see levenshtein_hyrroe2003_small_band) for a group of
 * native_simd<uint64_t>::size strings. The band (2 * max + 1 <= 63 diagonals) fits into a single word per
 * string and the window of the band moves along s2 identically for all lanes. Only the tracking of the
 * score in the last row depends on the length of the string of a lane.
 *
 * Requires max <= 31 and len1 > max for all active lanes.
 */
template <typename InputIt2>
void levenshtein_simd_small_band(size_t* dists, const BlockPatternMatchVector& PM, size_t words,
                                 const size_t* lens1, const bool* active, const Range<InputIt2>& s2,
                                 size_t max)
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t lanes = native_simd<uint64_t>::size;
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_deref_t<const InputIt2>>();

    const size_t n = s2.size();

    /* the lanes use the diagonal to track the score until column len1 - max and the last row afterwards */
    std::array<uint64_t, lanes> switch_col_, break_score_, failed_;
    size_t min_switch_col = n;
    for (size_t j = 0; j < lanes; ++j) {
        if (active[j]) {
            switch_col_[j] = lens1[j] - max;
            break_score_[j] = 2 * max + n - lens1[j];
            failed_[j] = 0;
            min_switch_col = std::min<size_t>(min_switch_col, lens1[j] - max);
        }
        else {
            switch_col_[j] = 0;
            break_score_[j] = 0;
            failed_[j] = ~UINT64_C(0);
        }
    }

    const native_simd<uint64_t> switch_col(switch_col_.data());
    const native_simd<uint64_t> break_score(break_score_.data());
    native_simd<uint64_t> failed(failed_.data());
    native_simd<uint64_t> horizontal_mask(static_cast<uint64_t>(0));
    const native_simd<uint64_t> zero(static_cast<uint64_t>(0));
    const native_simd<uint64_t> horizontal_start(UINT64_C(1) << 62);
    const native_simd<uint64_t> max_v(static_cast<uint64_t>(max));

    native_simd<uint64_t> VP(~UINT64_C(0) << (64 - max - 1));
    native_simd<uint64_t> VN(zero);

    struct Column {
        native_simd<uint64_t> D0, HP, HN;
    };

    auto column = [&](size_t i) -> Column {
        const auto ch = s2[i];
        ptrdiff_t start_pos = static_cast<ptrdiff_t>(max) + 1 - 64 + static_cast<ptrdiff_t>(i);

        /* Step 1: Computing D0 */
        native_simd<uint64_t> X(zero);
        if (start_pos < 0) {
            const uint64_t* PM_block = PM.get_row(0, ch);
            X = native_simd<uint64_t>(PM_block) << static_cast<int>(-start_pos);
        }
        else {
            size_t word = static_cast<size_t>(start_pos) / 64;
            int word_pos = static_cast<int>(static_cast<size_t>(start_pos) % 64);

            if (word < words) {
                const uint64_t* PM_row = nullptr;
                RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) PM_row = PM.get_row(0, ch);

                const uint64_t* PM_block =
                    extended_ascii_only ? PM_row + word * lanes : PM.get_row(word * lanes, ch);
                X = native_simd<uint64_t>(PM_block) >> word_pos;

                if (word + 1 < words && word_pos != 0) {
                    const uint64_t* PM_block2 = extended_ascii_only ? PM_row + (word + 1) * lanes
                                                                    : PM.get_row((word + 1) * lanes, ch);
                    X |= native_simd<uint64_t>(PM_block2) << (64 - word_pos);
                }
            }
        }
        native_simd<uint64_t> D0 = (((X & VP) + VP) ^ VP) | X | VN;

        /* Step 2: Computing HP and HN */
        native_simd<uint64_t> HP = VN | ~(D0 | VP);
        native_simd<uint64_t> HN = D0 & VP;

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;
        return {D0, HP, HN};
    };

    auto all_failed = [&]() {
        std::array<uint64_t, lanes> failed_arr;
        failed.storeu(failed_arr.data());
        bool all = true;
        for (size_t j = 0; j < lanes; ++j)
            all &= failed_arr[j] != 0;
        return all;
    };

    /* Phase 1: all lanes track the diagonal. The score of a lane is max + i - (number of columns, where
     * the top bit of D0 is set). It never decreases in this phase, so it is enough to check it every few
     * columns. */
    size_t i = 0;
    const size_t phase1_end = std::min(min_switch_col, n);
    native_simd<uint64_t> diag_sum(zero);
    while (i < phase1_end) {
        size_t block_end = std::min(phase1_end, i + 8);
        for (; i < block_end; ++i)
            diag_sum += column(i).D0 >> 63;

        native_simd<uint64_t> curr = max_v + native_simd<uint64_t>(static_cast<uint64_t>(i)) - diag_sum;
        failed |= curr > break_score;
        if (all_failed()) break;
    }
    native_simd<uint64_t> curr_dist = max_v + native_simd<uint64_t>(static_cast<uint64_t>(i)) - diag_sum;
    failed |= curr_dist > break_score;

    /* Phase 2: the lanes switch from the diagonal to the last row at different columns */
    if (!all_failed()) {
        for (; i < n; ++i) {
            auto c = column(i);

            const native_simd<uint64_t> col(static_cast<uint64_t>(i));
            horizontal_mask |= (switch_col == col) & horizontal_start;
            native_simd<uint64_t> on_diagonal = switch_col > col;

            curr_dist += ((~c.D0) >> 63) & on_diagonal;
            curr_dist -= ~((c.HP & horizontal_mask) == zero);
            curr_dist += ~((c.HN & horizontal_mask) == zero);
            horizontal_mask = horizontal_mask >> 1;

            failed |= curr_dist > break_score;
            if ((i & 7) == 7 && all_failed()) break;
        }
    }

    std::array<uint64_t, lanes> failed_res, dist_;
    failed.storeu(failed_res.data());
    curr_dist.storeu(dist_.data());
    for (size_t j = 0; j < lanes; ++j) {
        if (!active[j]) continue;
        dists[j] = (!failed_res[j] && dist_[j] <= max) ? static_cast<size_t>(dist_[j]) : max + 1;
    }
}

/**
 * @brief lanes of a batch, which can be within max edits of s2, and for these lanes e = len - n + max (in
 * [0, 2 * max]), where n is the length of s2. Only lanes with more than max_cutoff characters are active.
 */
template <typename T>
struct SmallBandCandidates {
    typename SmallBandSimd<T>::type active;
    typename SmallBandSimd<T>::type e;
};

template <typename T>
static inline SmallBandCandidates<T> small_band_candidates(const SmallBandBatch<T>& sb, size_t n, size_t max)
{
    using V = typename SmallBandSimd<T>::type;
    using Storage = MultiSmallBandStorage<T>;
    static constexpr size_t lanes = V::size;

    auto make = [](size_t x) { return V(static_cast<T>(x)); };
    const V maxv = make(max);
    const V zero = make(0);

    /* len - n modulo 2^W is exact, unless a length is at least 2^W - max away from n */
    const size_t far = (static_cast<size_t>(1) << Storage::W) - max;
    if (n - std::min(n, sb.min_len) < far && std::max(n, sb.max_len) - n < far) {
        const V d = V(sb.lens) - make(n);
        const V pos_ok = ~(d > maxv);
        const V neg_ok = ~(d == zero) & ~((zero - d) > maxv);
        const V active = V(sb.regular) & (pos_ok | neg_ok);
        return {active, (d + maxv) & active};
    }

    alignas(32) T active_[lanes];
    alignas(32) T e_[lanes];
    for (size_t j = 0; j < lanes; ++j) {
        const size_t len = sb.str_lens[j];
        const bool close = len > Storage::max_cutoff && len + max >= n && len <= n + max;
        active_[j] = close ? static_cast<T>(~static_cast<T>(0)) : static_cast<T>(0);
        e_[j] = close ? static_cast<T>(len + max - n) : static_cast<T>(0);
    }
    return {V(active_), V(e_)};
}

/**
 * @brief small band algorithm for max <= (W - 2) / 2 with one string per lane (W is the number of bits of T).
 * Handles strings with more than (W - 2) / 2 characters. The result of all other lanes is max + 1.
 */
template <typename T, typename InputIt2>
void levenshtein_simd_narrow_band(size_t* dists, const SmallBandBatch<T>& sb, const Range<InputIt2>& s2,
                                  size_t max)
{
    using V = typename SmallBandSimd<T>::type;
    using Storage = MultiSmallBandStorage<T>;
    static constexpr size_t lanes = V::size;
    static constexpr int W = Storage::W;
    static constexpr size_t words_per_vec = Storage::words_per_vec;

    const size_t n = s2.size();

    if (!sb.has_regular || n + max < sb.min_len || n > sb.max_len + max) {
        std::fill(dists, dists + lanes, max + 1);
        return;
    }

    auto make = [](size_t x) { return V(static_cast<T>(x)); };

    const SmallBandCandidates<T> candidates = small_band_candidates(sb, n, max);
    const V active = candidates.active;
    const V e = candidates.e;

    /* all active lanes switch to the last row in the last 2 * max columns */
    const size_t base = n > 2 * max ? n - 2 * max : 0;
    const V switch_rel = (e + make(n - 2 * max - base)) & active;
    const V break_score = (make(3 * max) - e) & active;
    V failed = ~active;

    const V maxv = make(max);
    const V zero = make(0);
    const V horizontal_start = make(static_cast<size_t>(1) << (W - 2));
    V horizontal_mask(zero);
    V VP = make(~static_cast<size_t>(0) << (W - max - 1));
    V VN(zero);
    V curr = make(max);

    struct Column {
        V D0, HP, HN;
    };

    auto column = [&](size_t i) -> Column {
        const size_t sp = max + i + 1;
        const size_t jb = sp / W;
        const int r = static_cast<int>(sp % W);
        const size_t word = sb.word_base + jb * words_per_vec;
        const V lo(sb.PM->get_row(word, s2[i]));
        const V hi(sb.PM->get_row(word + words_per_vec, s2[i]));
        const V X = (lo >> r) | (hi << (W - r));

        V D0 = (((X & VP) + VP) ^ VP) | X | VN;
        V HP = VN | ~(D0 | VP);
        V HN = D0 & VP;
        V D0s = D0 >> 1;
        VP = HN | ~(D0s | HP);
        VN = D0s & HP;
        return {D0, HP, HN};
    };

    auto all_failed = [&]() {
        alignas(32) uint64_t arr[words_per_vec];
        failed.storeu(reinterpret_cast<T*>(arr));
        uint64_t all = ~UINT64_C(0);
        for (size_t j = 0; j < words_per_vec; ++j)
            all &= arr[j];
        return all == ~UINT64_C(0);
    };

    if (all_failed()) {
        std::fill(dists, dists + lanes, max + 1);
        return;
    }

    size_t i = 0;
    const size_t phase1_end = std::min(base, n);
    while (i < phase1_end) {
        const size_t block_end = std::min(phase1_end, i + 4);
        for (; i < block_end; ++i)
            curr += (~column(i).D0) >> (W - 1);

        failed |= curr > break_score;
        if (all_failed()) break;
    }
    failed |= curr > break_score;

    if (!all_failed()) {
        for (; i < n; ++i) {
            const auto c = column(i);

            const V rel = make(i - base);
            horizontal_mask |= (switch_rel == rel) & horizontal_start;
            const V on_diagonal = switch_rel > rel;

            curr += (((~c.D0) >> (W - 1)) & on_diagonal);
            curr -= ~((c.HP & horizontal_mask) == zero);
            curr += ~((c.HN & horizontal_mask) == zero);
            horizontal_mask = horizontal_mask >> 1;

            failed |= curr > break_score;
            if ((i & 3) == 3 && all_failed()) break;
        }
    }

    const V ok = ~failed & ~(curr > maxv);
    const V res = (curr & ok) | (make(max + 1) & ~ok);
    alignas(32) T res_[lanes];
    res.storeu(res_);
    for (size_t j = 0; j < lanes; ++j)
        dists[j] = res_[j];
}

/**
 * @brief Hyyroe 2003 algorithm for the strings with at most (W - 2) / 2 characters, which fit into a lane.
 * Overwrites the results of these lanes in dists.
 *
 * Requires sb.has_short.
 */
template <typename T, typename InputIt2>
void levenshtein_simd_narrow_short(size_t* dists, const SmallBandBatch<T>& sb, const Range<InputIt2>& s2,
                                   size_t max)
{
    using V = typename SmallBandSimd<T>::type;
    using Storage = MultiSmallBandStorage<T>;
    static constexpr size_t lanes = V::size;
    static constexpr size_t words_per_vec = Storage::words_per_vec;

    const size_t n = s2.size();

    /* longer s2 is more than max edits away from all of these strings, which also prevents overflows */
    if (n > Storage::max_cutoff + max) return;

    const V zero(static_cast<T>(0));
    const V one(static_cast<T>(1));
    V VP(static_cast<T>(~static_cast<T>(0)));
    V VN(zero);
    V curr(sb.short_lens);
    const V mask(sb.short_masks);

    const size_t word = sb.word_base + words_per_vec;
    for (const auto& ch : s2) {
        const V X(sb.PM->get_row(word, ch));
        const V D0 = (((X & VP) + VP) ^ VP) | X | VN;

        V HP = VN | ~(D0 | VP);
        V HN = D0 & VP;

        curr -= ~((HP & mask) == zero);
        curr += ~((HN & mask) == zero);

        HP = (HP << 1) | one;
        HN = HN << 1;

        VP = HN | ~(D0 | HP);
        VN = HP & D0;
    }

    alignas(32) T res_[lanes];
    curr.storeu(res_);
    for (size_t j = 0; j < lanes; ++j) {
        const size_t len1 = sb.str_lens[j];
        if (len1 > Storage::max_cutoff) continue;

        const size_t score = len1 ? static_cast<size_t>(res_[j]) : n;
        dists[j] = score <= max ? score : max + 1;
    }
}

/**
 * @brief blockwise uniform Levenshtein distance of a group of native_simd<uint64_t>::size strings (one per
 * lane) against s2. See MultiLongPatternStorage for the layout of the bitvectors.
 *
 * Instead of tracking the score of the last bit of every string, the distance is calculated from the
 * vertical deltas in the final column: D[m][n] = D[0][n] + sum(VP) - sum(VN).
 *
 * The Ukkonen band only depends on the diagonals, which are the same for all lanes, so all lanes process
 * the same blocks in every column. Strings which differ by more than max in length are ignored.
 *
 * @param dists   result array with `lanes` elements. Receives the distance for every lane, or max + 1 when
 *                it exceeds max
 */
template <typename InputIt2>
void levenshtein_simd_blockwise(size_t* dists, const BlockPatternMatchVector& PM, size_t words,
                                const size_t* lens1, const Range<InputIt2>& s2, size_t max)
{
#    ifdef RAPIDFUZZ_AVX2
    using namespace simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
    using namespace simd_neon;
#    else
    using namespace simd_sse2;
#    endif
    static constexpr size_t lanes = native_simd<uint64_t>::size;
    static constexpr ptrdiff_t word_size = 64;
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_deref_t<InputIt2>>();

    const size_t len2 = s2.size();
    const ptrdiff_t n = static_cast<ptrdiff_t>(len2);

    /* the band is the union of the diagonals [lo, hi] (column - row), that can be part of a path with at
     * most max edits, of all lanes */
    ptrdiff_t band_lo = 0;
    ptrdiff_t band_hi = 0;
    bool any_active = false;
    bool active[lanes];

    for (size_t j = 0; j < lanes; ++j) {
        size_t m = lens1[j];
        active[j] = false;
        if (m == 0) {
            dists[j] = (len2 <= max) ? len2 : max + 1;
            continue;
        }

        dists[j] = max + 1;
        size_t k = std::min(max, std::max(m, len2));
        if (abs_diff(m, len2) > k) continue;

        active[j] = true;
        ptrdiff_t delta = n - static_cast<ptrdiff_t>(m);
        ptrdiff_t half = static_cast<ptrdiff_t>((k - abs_diff(m, len2)) / 2);
        ptrdiff_t lo = std::min<ptrdiff_t>(0, delta) - half;
        ptrdiff_t hi = std::max<ptrdiff_t>(0, delta) + half;
        band_lo = any_active ? std::min(band_lo, lo) : lo;
        band_hi = any_active ? std::max(band_hi, hi) : hi;
        any_active = true;
    }

    if (!any_active) return;

    /* small band optimization: the band fits into a single word */
    if (max <= 31) {
        bool small_band = true;
        for (size_t j = 0; j < lanes; ++j)
            if (active[j] && lens1[j] <= max) small_band = false;

        if (small_band) {
            levenshtein_simd_small_band(dists, PM, words, lens1, active, s2, max);
            return;
        }
    }

    std::vector<uint64_t> VP(words * lanes, ~UINT64_C(0));
    std::vector<uint64_t> VN(words * lanes, 0);

    /* T is the score D[64 * first_block][column] of the row above the first block of the band */
    std::array<uint64_t, lanes> T;
    T.fill(0);
    size_t first_block = 0;

    const native_simd<uint64_t> one(static_cast<uint64_t>(1));

    /* the diagonal score is at most col, so it can not exceed max before column max + 1 */
    ptrdiff_t next_check = static_cast<ptrdiff_t>(std::min<size_t>(max, len2)) + 1;
    auto iter_s2 = s2.begin();
    for (ptrdiff_t col = 1; col <= n; ++col, ++iter_s2) {
        /* band in bit indices (row - 1) */
        ptrdiff_t first_bit = col - band_hi - 1;
        ptrdiff_t last_bit = col - band_lo - 1;
        size_t new_first = first_bit > 0 ? static_cast<size_t>(first_bit / word_size) : 0;
        size_t last_block = std::min(words - 1, static_cast<size_t>(last_bit / word_size));

        /* the band left the matrix, so the distance is larger than max for all lanes */
        if (new_first >= words) return;

        /* the blocks above the band do not change anymore. Move their score into T */
        for (; first_block < new_first; ++first_block) {
            auto vp = popcount(native_simd<uint64_t>(&VP[first_block * lanes]));
            auto vn = popcount(native_simd<uint64_t>(&VN[first_block * lanes]));
            for (size_t j = 0; j < lanes; ++j)
                T[j] += static_cast<uint64_t>(vp[j]) - static_cast<uint64_t>(vn[j]);
        }
        for (size_t j = 0; j < lanes; ++j)
            T[j] += 1;

        native_simd<uint64_t> HP_carry = one;
        native_simd<uint64_t> HN_carry(static_cast<uint64_t>(0));
        const uint64_t* PM_row = nullptr;
        RAPIDFUZZ_IF_CONSTEXPR (extended_ascii_only) PM_row = PM.get_row(0, *iter_s2);

        for (size_t block = first_block; block <= last_block; ++block) {
            const uint64_t* PM_block =
                extended_ascii_only ? PM_row + block * lanes : PM.get_row(block * lanes, *iter_s2);

            native_simd<uint64_t> VP_b(&VP[block * lanes]);
            native_simd<uint64_t> VN_b(&VN[block * lanes]);

            /* Step 1: Computing D0 */
            native_simd<uint64_t> X = native_simd<uint64_t>(PM_block) | HN_carry;
            native_simd<uint64_t> D0 = (((X & VP_b) + VP_b) ^ VP_b) | X | VN_b;

            /* Step 2: Computing HP and HN */
            native_simd<uint64_t> HP = VN_b | ~(D0 | VP_b);
            native_simd<uint64_t> HN = D0 & VP_b;

            native_simd<uint64_t> HP_carry_next = HP >> 63;
            native_simd<uint64_t> HN_carry_next = HN >> 63;

            /* Step 4: Computing VP and VN */
            HP = (HP << 1) | HP_carry;
            HN = (HN << 1) | HN_carry;
            HP_carry = HP_carry_next;
            HN_carry = HN_carry_next;

            (HN | ~(D0 | HP)).storeu(&VP[block * lanes]);
            (HP & D0).storeu(&VN[block * lanes]);
        }

        /* D[row][col] can never be smaller than the value earlier on the same diagonal. So the score on the
         * diagonal of the last cell is a lower bound of the distance. Stop once it exceeds max for all
         * lanes. The score on a diagonal grows by at most 1 per column, so after a check which finds a
         * lane with score d, none of the lanes can be sure to exceed max before max + 1 - d more columns. */
        if (col >= next_check) {
            bool any_alive = false;
            ptrdiff_t skip = 32;
            for (size_t j = 0; j < lanes; ++j) {
                if (!active[j]) continue;

                ptrdiff_t row = col - (n - static_cast<ptrdiff_t>(lens1[j]));
                if (row < 1) {
                    any_alive = true;
                    break;
                }

                uint64_t dist = T[j];
                size_t remaining = static_cast<size_t>(row) - first_block * 64;
                for (size_t block = first_block; remaining > 0; ++block) {
                    size_t bits = std::min<size_t>(64, remaining);
                    uint64_t mask = (bits == 64) ? ~UINT64_C(0) : ((UINT64_C(1) << bits) - 1);
                    dist += popcount(VP[block * lanes + j] & mask);
                    dist -= popcount(VN[block * lanes + j] & mask);
                    remaining -= bits;
                }
                if (dist <= max) {
                    any_alive = true;
                    skip = std::max<ptrdiff_t>(
                        skip, static_cast<ptrdiff_t>(std::min<uint64_t>(max - dist, len2)) + 1);
                    break;
                }
            }
            if (!any_alive) return;
            next_check = col + skip;
        }
    }

    for (size_t j = 0; j < lanes; ++j) {
        size_t m = lens1[j];
        if (!active[j]) continue;

        uint64_t dist = T[j];
        for (size_t block = first_block; block < words; ++block) {
            size_t bits = (m > block * 64) ? std::min<size_t>(64, m - block * 64) : 0;
            if (bits == 0) break;
            uint64_t mask = (bits == 64) ? ~UINT64_C(0) : ((UINT64_C(1) << bits) - 1);
            dist += popcount(VP[block * lanes + j] & mask);
            dist -= popcount(VN[block * lanes + j] & mask);
        }
        dists[j] = (dist <= max) ? static_cast<size_t>(dist) : max + 1;
    }
}
#endif

template <typename InputIt2>
size_t levenshtein_hyrroe2003_small_band(const BlockPatternMatchVector& PM, size_t len1,
                                         const Range<InputIt2>& s2, size_t max)
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_deref_t<const InputIt2>>();

    /* VP is set to 1^m. */
    uint64_t VP = ~UINT64_C(0) << (64 - max - 1);
    uint64_t VN = 0;

    const auto words = PM.size();
    size_t currDist = max;
    uint64_t diagonal_mask = UINT64_C(1) << 63;
    uint64_t horizontal_mask = UINT64_C(1) << 62;
    ptrdiff_t start_pos = static_cast<ptrdiff_t>(max) + 1 - 64;

    /* score can decrease along the horizontal, but not along the diagonal */
    size_t break_score = 2 * max + s2.size() - len1;

    /* Searching */
    size_t i = 0;
    if (len1 > max) {
        for (; i < len1 - max; ++i, ++start_pos) {
            /* Step 1: Computing D0 */
            uint64_t PM_j = 0;
            if (start_pos < 0) {
                PM_j = PM.get(0, s2[i]) << (-start_pos);
            }
            else {
                size_t word = static_cast<size_t>(start_pos) / 64;
                size_t word_pos = static_cast<size_t>(start_pos) % 64;

                const uint64_t* PM_row = PM.get_row(word, s2[i]);
                PM_j = PM_row[0] >> word_pos;

                if (word + 1 < words && word_pos != 0) {
                    bool same_row =
                        extended_ascii_only || (word + 1) % BlockPatternMatchVector::group_size != 0;
                    PM_j |= (same_row ? PM_row[1] : PM.get(word + 1, s2[i])) << (64 - word_pos);
                }
            }
            uint64_t X = PM_j;
            uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

            /* Step 2: Computing HP and HN */
            uint64_t HP = VN | ~(D0 | VP);
            uint64_t HN = D0 & VP;

            /* Step 3: Computing the value D[m,j] */
            currDist += !bool(D0 & diagonal_mask);

            if (currDist > break_score) return max + 1;

            /* Step 4: Computing Vp and VN */
            VP = HN | ~((D0 >> 1) | HP);
            VN = (D0 >> 1) & HP;
        }
    }

    for (; i < s2.size(); ++i, ++start_pos) {
        /* Step 1: Computing D0 */
        uint64_t PM_j = 0;
        if (start_pos < 0) {
            PM_j = PM.get(0, s2[i]) << (-start_pos);
        }
        else {
            size_t word = static_cast<size_t>(start_pos) / 64;
            size_t word_pos = static_cast<size_t>(start_pos) % 64;

            const uint64_t* PM_row = PM.get_row(word, s2[i]);
            PM_j = PM_row[0] >> word_pos;

            if (word + 1 < words && word_pos != 0) {
                bool same_row = extended_ascii_only || (word + 1) % BlockPatternMatchVector::group_size != 0;
                PM_j |= (same_row ? PM_row[1] : PM.get(word + 1, s2[i])) << (64 - word_pos);
            }
        }
        uint64_t X = PM_j;
        uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        currDist += bool(HP & horizontal_mask);
        currDist -= bool(HN & horizontal_mask);
        horizontal_mask >>= 1;

        if (currDist > break_score) return max + 1;

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;
    }

    return (currDist <= max) ? currDist : max + 1;
}

template <bool RecordMatrix, typename InputIt1, typename InputIt2>
auto levenshtein_hyrroe2003_small_band(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t max)
    -> LevenshteinResult<RecordMatrix, false>
{
    assert(max <= s1.size());
    assert(max <= s2.size());
    assert(s2.size() >= s1.size() - max);

    /* VP is set to 1^m. Shifting by bitwidth would be undefined behavior */
    uint64_t VP = ~UINT64_C(0) << (64 - max - 1);
    uint64_t VN = 0;

    LevenshteinResult<RecordMatrix, false> res;
    res.dist = max;
    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getMatrixRef(res);
        res_.VP = ShiftedBitMatrix<uint64_t>(s2.size(), 1, ~UINT64_C(0));
        res_.VN = ShiftedBitMatrix<uint64_t>(s2.size(), 1, 0);

        ptrdiff_t start_offset = static_cast<ptrdiff_t>(max) + 2 - 64;
        for (size_t i = 0; i < s2.size(); ++i) {
            res_.VP.set_offset(i, start_offset + static_cast<ptrdiff_t>(i));
            res_.VN.set_offset(i, start_offset + static_cast<ptrdiff_t>(i));
        }
    }

    uint64_t diagonal_mask = UINT64_C(1) << 63;
    uint64_t horizontal_mask = UINT64_C(1) << 62;

    /* score can decrease along the horizontal, but not along the diagonal */
    size_t break_score = 2 * max + s2.size() - (s1.size());
    HybridGrowingHashmap<uint64_t, std::pair<ptrdiff_t, uint64_t>> PM;

    auto iter_s1 = s1.begin();
    for (ptrdiff_t j = -static_cast<ptrdiff_t>(max); j < 0; ++iter_s1, ++j) {
        auto& x = PM[*iter_s1];
        /* a character seen for the first time has x = {0, 0}: there are no bits to shift,
         * and j - x.first would be a negative shift */
        if (x.second) x.second = shr64(x.second, j - x.first);
        x.second |= UINT64_C(1) << 63;
        x.first = j;
    }

    /* Searching */
    size_t i = 0;
    auto iter_s2 = s2.begin();
    for (; i < s1.size() - max; ++iter_s2, ++iter_s1, ++i) {
        /* Step 1: Computing D0 */
        /* update bitmasks online */
        uint64_t PM_j = 0;
        {
            auto& x = PM[*iter_s1];
            x.second = shr64(x.second, static_cast<ptrdiff_t>(i) - x.first) | (UINT64_C(1) << 63);
            x.first = static_cast<ptrdiff_t>(i);
        }
        {
            auto x = PM.get(*iter_s2);
            PM_j = shr64(x.second, static_cast<ptrdiff_t>(i) - x.first);
        }

        uint64_t X = PM_j;
        uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        res.dist += !bool(D0 & diagonal_mask);

        if (res.dist > break_score) {
            res.dist = max + 1;
            return res;
        }

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getMatrixRef(res);
            res_.VP[i][0] = VP;
            res_.VN[i][0] = VN;
        }
    }

    for (; i < s2.size(); ++iter_s2, ++i) {
        /* Step 1: Computing D0 */
        /* update bitmasks online */
        uint64_t PM_j = 0;
        if (iter_s1 != s1.end()) {
            auto& x = PM[*iter_s1];
            x.second = shr64(x.second, static_cast<ptrdiff_t>(i) - x.first) | (UINT64_C(1) << 63);
            x.first = static_cast<ptrdiff_t>(i);
            ++iter_s1;
        }
        {
            auto x = PM.get(*iter_s2);
            PM_j = shr64(x.second, static_cast<ptrdiff_t>(i) - x.first);
        }

        uint64_t X = PM_j;
        uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

        /* Step 2: Computing HP and HN */
        uint64_t HP = VN | ~(D0 | VP);
        uint64_t HN = D0 & VP;

        /* Step 3: Computing the value D[m,j] */
        res.dist += bool(HP & horizontal_mask);
        res.dist -= bool(HN & horizontal_mask);
        horizontal_mask >>= 1;

        if (res.dist > break_score) {
            res.dist = max + 1;
            return res;
        }

        /* Step 4: Computing Vp and VN */
        VP = HN | ~((D0 >> 1) | HP);
        VN = (D0 >> 1) & HP;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getMatrixRef(res);
            res_.VP[i][0] = VP;
            res_.VN[i][0] = VN;
        }
    }

    if (res.dist > max) res.dist = max + 1;

    return res;
}

/**
 * @param stop_row specifies the row to record when using RecordBitRow
 */
template <bool RecordMatrix, bool RecordBitRow, typename InputIt2>
auto levenshtein_hyrroe2003_block(const BlockPatternMatchVector& PM, size_t len1, const Range<InputIt2>& s2,
                                  size_t max = std::numeric_limits<size_t>::max(),
                                  size_t stop_row = std::numeric_limits<size_t>::max())
    -> LevenshteinResult<RecordMatrix, RecordBitRow>
{
    static constexpr bool extended_ascii_only =
        BlockPatternMatchVector::extended_ascii_only<iter_deref_t<InputIt2>>();

    LevenshteinResult<RecordMatrix, RecordBitRow> res;
    if (max < abs_diff(len1, s2.size())) {
        res.dist = max + 1;
        return res;
    }

    size_t word_size = sizeof(uint64_t) * 8;
    size_t words = PM.size();
    std::vector<LevenshteinRow> vecs(words);
    std::vector<size_t> scores(words);
    uint64_t Last = UINT64_C(1) << ((len1 - 1) % word_size);

    for (size_t i = 0; i < words - 1; ++i)
        scores[i] = (i + 1) * word_size;

    scores[words - 1] = len1;

    RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
        auto& res_ = getMatrixRef(res);
        size_t full_band = std::min(len1, 2 * max + 1);
        size_t full_band_words = std::min(words, full_band / word_size + 2);
        res_.VP = ShiftedBitMatrix<uint64_t>(s2.size(), full_band_words, ~UINT64_C(0));
        res_.VN = ShiftedBitMatrix<uint64_t>(s2.size(), full_band_words, 0);
    }

    RAPIDFUZZ_IF_CONSTEXPR (RecordBitRow) {
        auto& res_ = getBitRowRef(res);
        res_.first_block = 0;
        res_.last_block = 0;
        res_.prev_score = 0;
    }

    max = std::min(max, std::max(len1, s2.size()));

    /* first_block is the index of the first block in Ukkonen band. */
    size_t first_block = 0;
    /* last_block is the index of the last block in Ukkonen band. */
    size_t last_block =
        std::min(words, ceil_div(std::min(max, (max + len1 - s2.size()) / 2) + 1, word_size)) - 1;

    /* Searching */
    auto iter_s2 = s2.begin();
    for (size_t row = 0; row < s2.size(); ++iter_s2, ++row) {
        uint64_t HP_carry = 1;
        uint64_t HN_carry = 0;

        RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
            auto& res_ = getMatrixRef(res);
            res_.VP.set_offset(row, static_cast<ptrdiff_t>(first_block * word_size));
            res_.VN.set_offset(row, static_cast<ptrdiff_t>(first_block * word_size));
        }

        auto advance_block = [&](size_t word, uint64_t PM_j) {
            /* Step 1: Computing D0 */
            uint64_t VN = vecs[word].VN;
            uint64_t VP = vecs[word].VP;

            uint64_t X = PM_j | HN_carry;
            uint64_t D0 = (((X & VP) + VP) ^ VP) | X | VN;

            /* Step 2: Computing HP and HN */
            uint64_t HP = VN | ~(D0 | VP);
            uint64_t HN = D0 & VP;

            uint64_t HP_carry_temp = HP_carry;
            uint64_t HN_carry_temp = HN_carry;
            if (word < words - 1) {
                HP_carry = HP >> 63;
                HN_carry = HN >> 63;
            }
            else {
                HP_carry = bool(HP & Last);
                HN_carry = bool(HN & Last);
            }

            /* Step 4: Computing Vp and VN */
            HP = (HP << 1) | HP_carry_temp;
            HN = (HN << 1) | HN_carry_temp;

            vecs[word].VP = HN | ~(D0 | HP);
            vecs[word].VN = HP & D0;

            RAPIDFUZZ_IF_CONSTEXPR (RecordMatrix) {
                auto& res_ = getMatrixRef(res);
                res_.VP[row][word - first_block] = vecs[word].VP;
                res_.VN[row][word - first_block] = vecs[word].VN;
            }

            return static_cast<int64_t>(HP_carry) - static_cast<int64_t>(HN_carry);
        };

        auto get_row_num = [&](size_t word) {
            if (word + 1 == words) return len1 - 1;
            return (word + 1) * word_size - 1;
        };

        /* 1 byte characters fetch the row once, others reload it at the start of each group */
        const uint64_t* PM_row = extended_ascii_only ? PM.get_row(0, *iter_s2) + first_block : nullptr;
        for (size_t word = first_block; word <= last_block /* - 1*/; word++) {
            if (!extended_ascii_only &&
                (word == first_block || word % BlockPatternMatchVector::group_size == 0))
                PM_row = PM.get_row(word, *iter_s2);
            /* Step 3: Computing the value D[m,j] */
            scores[word] =
                static_cast<size_t>(static_cast<ptrdiff_t>(scores[word]) + advance_block(word, *PM_row++));
        }

        max = static_cast<size_t>(
            std::min(static_cast<ptrdiff_t>(max),
                     static_cast<ptrdiff_t>(scores[last_block]) +
                         std::max(static_cast<ptrdiff_t>(s2.size()) - static_cast<ptrdiff_t>(row) - 1,
                                  static_cast<ptrdiff_t>(len1) -
                                      (static_cast<ptrdiff_t>((1 + last_block) * word_size - 1) - 1))));

        /*---------- Adjust number of blocks according to Ukkonen ----------*/
        // todo on the last word instead of word_size often len1 % 64 should be used

        /* Band adjustment: last_block */
        /*  If block is not beneath band, calculate next block. Only next because others are certainly beneath
         * band. */
        if (last_block + 1 < words) {
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + len1) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            if (static_cast<ptrdiff_t>(get_row_num(last_block)) < cond) {
                last_block++;
                vecs[last_block].VP = ~UINT64_C(0);
                vecs[last_block].VN = 0;

                size_t chars_in_block = (last_block + 1 == words) ? ((len1 - 1) % word_size + 1) : 64;
                scores[last_block] = scores[last_block - 1] + chars_in_block -
                                     opt_static_cast<size_t>(HP_carry) + opt_static_cast<size_t>(HN_carry);
                // todo probably wrong types
                scores[last_block] =
                    static_cast<size_t>(static_cast<ptrdiff_t>(scores[last_block]) +
                                        advance_block(last_block, PM.get(last_block, *iter_s2)));
            }
        }

        for (; last_block >= first_block; --last_block) {
            /* in band if score <= k where score >= score_last - word_size + 1 */
            bool in_band_cond1 = scores[last_block] < max + word_size;

            /* in band if row <= max - score - len2 + len1 + i
             * if the condition is met for the first cell in the block, it
             * is met for all other cells in the blocks as well
             *
             * this uses a more loose condition similar to edlib:
             * https://github.com/Martinsos/edlib
             */
            ptrdiff_t cond = static_cast<ptrdiff_t>(max + 2 * word_size + row + len1 + 1) -
                             static_cast<ptrdiff_t>(scores[last_block] + 2 + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(last_block)) <= cond;

            if (in_band_cond1 && in_band_cond2) break;
        }

        /* Band adjustment: first_block */
        for (; first_block <= last_block; ++first_block) {
            /* in band if score <= k where score >= score_last - word_size + 1 */
            bool in_band_cond1 = scores[first_block] < max + word_size;

            /* in band if row >= score - max - len2 + len1 + i
             * if this condition is met for the last cell in the block, it
             * is met for all other cells in the blocks as well
             */
            ptrdiff_t cond = static_cast<ptrdiff_t>(scores[first_block] + len1 + row) -
                             static_cast<ptrdiff_t>(max + s2.size());
            bool in_band_cond2 = static_cast<ptrdiff_t>(get_row_num(first_block)) >= cond;

            if (in_band_cond1 && in_band_cond2) break;
        }

        /* distance is larger than max, so band stops to exist */
        if (last_block < first_block) {
            res.dist = max + 1;
            return res;
        }

        RAPIDFUZZ_IF_CONSTEXPR (RecordBitRow) {
            if (row == stop_row) {
                auto& res_ = getBitRowRef(res);
                if (first_block == 0)
                    res_.prev_score = stop_row + 1;
                else {
                    /* count backwards to find score at last position in previous block */
                    size_t relevant_bits = std::min((first_block + 1) * 64, len1) % 64;
                    uint64_t mask = ~UINT64_C(0);
                    if (relevant_bits) mask >>= 64 - relevant_bits;

                    res_.prev_score = scores[first_block] + popcount(vecs[first_block].VN & mask) -
                                      popcount(vecs[first_block].VP & mask);
                }

                res_.first_block = first_block;
                res_.last_block = last_block;
                res_.vecs = std::move(vecs);

                /* unknown so make sure it is <= max */
                res_.dist = 0;
                return res;
            }
        }
    }

    res.dist = scores[words - 1];

    if (res.dist > max) res.dist = max + 1;

    return res;
}

/**
 * @brief one round of the diagonal transition algorithm: extends all paths with d - 1 edits by one edit
 *
 * prev and cur hold the furthest x on every diagonal k = x - y. The strings are accessed through a and b,
 * so the same function is used for the reverse search on the reversed strings.
 *
 * @param touched
 *   true once a point reached the last row or column. As long as this did not happen no neighbour can be
 *   outside of the matrix, so the bounds checks can be skipped.
 * @return the furthest x of this round
 */
template <typename InputIt1, typename InputIt2>
ptrdiff_t levenshtein_lv_round(const ptrdiff_t* prev, ptrdiff_t* cur, ptrdiff_t k_lo, ptrdiff_t k_hi,
                               ptrdiff_t len1, ptrdiff_t len2, InputIt1 a, InputIt2 b, bool& touched)
{
    constexpr ptrdiff_t invalid = std::numeric_limits<ptrdiff_t>::min() / 4;
    ptrdiff_t max_x = 0;

    if (!touched) {
        bool reached_end = false;
        for (ptrdiff_t k = k_lo; k <= k_hi; ++k) {
            /* substitution, deletion (x + 1) and insertion (y + 1) */
            ptrdiff_t x = std::max(std::max(prev[k] + 1, prev[k - 1] + 1), prev[k + 1]);
            /* the end of the diagonal depends on k only */
            size_t limit = static_cast<size_t>(std::min(len1, len2 + k) - x);
            size_t snake = common_prefix_length(a + x, b + (x - k), limit);
            reached_end |= (snake == limit);
            x += static_cast<ptrdiff_t>(snake);
            cur[k] = x;
            max_x = std::max(max_x, x);
        }
        touched = reached_end;
    }
    else {
        for (ptrdiff_t k = k_lo; k <= k_hi; ++k) {
            ptrdiff_t x = std::max(std::max(prev[k] + 1, prev[k - 1] + 1), prev[k + 1]);
            if (x < 0) {
                cur[k] = invalid;
                continue;
            }

            /* stay inside of the matrix */
            x = std::min(std::min(x, len1), len2 + k);
            size_t limit = static_cast<size_t>(std::min(len1, len2 + k) - x);
            x += static_cast<ptrdiff_t>(common_prefix_length(a + x, b + (x - k), limit));
            cur[k] = x;
            max_x = std::max(max_x, x);
        }
    }

    return max_x;
}

/**
 * @brief uniform Levenshtein distance using the bidirectional variant of the diagonal transition algorithm.
 *
 * A forward and a reverse search are advanced alternately (f0, r0, f1, r1, ...) until their wavefronts
 * cross on a diagonal. A crossing after d_f and d_r edits is a path with at most d_f + d_r edits, and
 * for an optimal path with D edits the wavefronts have to cross at the balanced split
 * (ceil(D / 2), floor(D / 2)). So the first crossing is the distance. Each search only needs about D / 2
 * edits, which halves the number of diagonals compared to the unidirectional version (D^2 / 4 instead of
 * D^2 / 2).
 */
template <typename InputIt1, typename InputIt2>
size_t levenshtein_landau_vishkin_bidirectional(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                                size_t max)
{
    using Char1 = iter_value_t<InputIt1>;
    using Char2 = iter_value_t<InputIt2>;

    if (abs_diff(s1.size(), s2.size()) > max) return max + 1;
    max = std::min(max, std::max(s1.size(), s2.size()));

    const ptrdiff_t len1 = static_cast<ptrdiff_t>(s1.size());
    const ptrdiff_t len2 = static_cast<ptrdiff_t>(s2.size());
    const ptrdiff_t delta = len1 - len2;
    constexpr ptrdiff_t invalid = std::numeric_limits<ptrdiff_t>::min() / 4;

    /* the reverse search is a forward search on the reversed strings */
    std::vector<Char1> rev1(s1.size());
    std::vector<Char2> rev2(s2.size());
    std::reverse_copy(s1.begin(), s1.end(), rev1.begin());
    std::reverse_copy(s2.begin(), s2.end(), rev2.begin());

    /* every search only needs to find about half of the edits */
    const ptrdiff_t max_rounds = static_cast<ptrdiff_t>(max / 2) + 1;
    const ptrdiff_t half = max_rounds + 2;
    const size_t width = static_cast<size_t>(2 * half + 3);
    std::vector<ptrdiff_t> buffer(4 * width, invalid);
    /* prev holds the latest wavefront after a round, since the buffers are swapped at its end */
    ptrdiff_t* prev_f = buffer.data() + half + 1;
    ptrdiff_t* cur_f = prev_f + width;
    ptrdiff_t* prev_r = cur_f + width;
    ptrdiff_t* cur_r = prev_r + width;
    /* the substitution of the virtual cell before the first one reaches (0, 0) */
    prev_f[0] = -1;
    prev_r[0] = -1;

    bool touched_f = false;
    bool touched_r = false;
    ptrdiff_t max_f = 0;
    ptrdiff_t max_r = 0;
    ptrdiff_t klo_f = 0, khi_f = 0, klo_r = 0, khi_r = 0;

    /* the wavefronts cross, when a point of the forward search is at or behind a point of the reverse
     * search on the same diagonal. A diagonal k of the forward search is diagonal delta - k for the
     * reverse search */
    auto cross = [&]() {
        ptrdiff_t lo = std::max(klo_f, delta - khi_r);
        ptrdiff_t hi = std::min(khi_f, delta - klo_r);
        for (ptrdiff_t k = lo; k <= hi; ++k) {
            if (prev_f[k] + prev_r[delta - k] >= len1) return true;
        }
        return false;
    };

    for (ptrdiff_t d = 0; d <= max_rounds; ++d) {
        /* diagonals outside of [-len2, len1] are outside of the matrix */
        const ptrdiff_t k_lo = std::max(-d, -len2);
        const ptrdiff_t k_hi = std::min(d, len1);

        klo_f = k_lo;
        khi_f = k_hi;
        max_f =
            levenshtein_lv_round(prev_f, cur_f, k_lo, k_hi, len1, len2, s1.begin(), s2.begin(), touched_f);
        std::swap(prev_f, cur_f);
        /* forward d edits against reverse d - 1 edits */
        if (d > 0 && max_f + max_r >= len1 && cross()) {
            size_t dist = static_cast<size_t>(2 * d - 1);
            return (dist <= max) ? dist : max + 1;
        }

        klo_r = k_lo;
        khi_r = k_hi;
        max_r =
            levenshtein_lv_round(prev_r, cur_r, k_lo, k_hi, len1, len2, rev1.data(), rev2.data(), touched_r);
        std::swap(prev_r, cur_r);
        /* forward d edits against reverse d edits */
        if (max_f + max_r >= len1 && cross()) {
            size_t dist = static_cast<size_t>(2 * d);
            return (dist <= max) ? dist : max + 1;
        }
    }

    return max + 1;
}

/**
 * The diagonal transition algorithm is only faster than the bit-parallel algorithms for few differences.
 * So it is only used when the score cutoff limits the number of differences to a small fraction of the
 * length, where it was measured to be faster than the banded bit-parallel algorithm even when the
 * distance is above the cutoff. It uses direct comparisons of the characters, which are only fast for
 * pointers to the same integral type. Wider characters make the bit-parallel algorithm slower, so more
 * differences are allowed for them.
 *
 * @return true when dist was calculated
 */
template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<use_word_compare<InputIt1, InputIt2>::value, bool>
levenshtein_try_landau_vishkin(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_cutoff,
                               size_t& dist)
{
    constexpr size_t min_len = 256;
    if (std::min(s1.size(), s2.size()) < min_len) return false;

    size_t budget = std::max(s1.size(), s2.size()) / (sizeof(iter_value_t<InputIt1>) == 1 ? 150 : 80);
    if (score_cutoff > budget) return false;

    /* a distance above score_cutoff is returned as score_cutoff + 1 */
    dist = levenshtein_landau_vishkin_bidirectional(s1, s2, score_cutoff);
    return true;
}

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<!use_word_compare<InputIt1, InputIt2>::value, bool>
levenshtein_try_landau_vishkin(const Range<InputIt1>&, const Range<InputIt2>&, size_t, size_t&)
{
    return false;
}

template <typename InputIt1, typename InputIt2>
size_t uniform_levenshtein_distance(const BlockPatternMatchVector& block, Range<InputIt1> s1,
                                    Range<InputIt2> s2, size_t score_cutoff, size_t score_hint)
{
    /* upper bound */
    score_cutoff = std::min(score_cutoff, std::max(s1.size(), s2.size()));
    if (score_hint < 31) score_hint = 31;

    // when no differences are allowed a direct comparision is sufficient
    if (score_cutoff == 0) return s1 != s2;

    if (score_cutoff < abs_diff(s1.size(), s2.size())) return score_cutoff + 1;

    // important to catch, since this causes block to be empty -> raises exception on access
    if (s1.empty()) return (s2.size() <= score_cutoff) ? s2.size() : score_cutoff + 1;

    /* do this first, since we can not remove any affix in encoded form
     * todo actually we could at least remove the common prefix and just shift the band
     */
    if (score_cutoff >= 4) {
        // todo could safe up to 25% even without max when ignoring irrelevant paths
        // in the upper and lower corner
        size_t full_band = std::min(s1.size(), 2 * score_cutoff + 1);

        if (s1.size() < 65)
            return levenshtein_hyrroe2003<false, false>(block, s1.size(), s2, score_cutoff).dist;
        else if (full_band <= 64)
            return levenshtein_hyrroe2003_small_band(block, s1.size(), s2, score_cutoff);

        /* the band has to be at least as wide as the length difference, so the hint can not be smaller */
        score_hint = std::max(score_hint, abs_diff(s1.size(), s2.size()));

        while (score_hint < score_cutoff) {
            full_band = std::min(s1.size(), 2 * score_hint + 1);

            size_t score;
            if (full_band <= 64)
                score = levenshtein_hyrroe2003_small_band(block, s1.size(), s2, score_hint);
            else
                score = levenshtein_hyrroe2003_block<false, false>(block, s1.size(), s2, score_hint).dist;

            if (score <= score_hint) return score;

            if (std::numeric_limits<size_t>::max() / 2 < score_hint) break;

            score_hint *= 2;
        }

        return levenshtein_hyrroe2003_block<false, false>(block, s1.size(), s2, score_cutoff).dist;
    }

    /* common affix does not effect Levenshtein distance */
    remove_common_affix(s1, s2);
    if (s1.empty() || s2.empty()) return s1.size() + s2.size();

    return levenshtein_mbleven2018(s1, s2, score_cutoff);
}

template <typename InputIt1, typename InputIt2>
size_t uniform_levenshtein_distance(Range<InputIt1> s1, Range<InputIt2> s2, size_t score_cutoff,
                                    size_t score_hint)
{
    /* Swapping the strings so the second string is shorter */
    if (s1.size() < s2.size()) return uniform_levenshtein_distance(s2, s1, score_cutoff, score_hint);

    /* upper bound */
    score_cutoff = std::min(score_cutoff, std::max(s1.size(), s2.size()));
    if (score_hint < 31) score_hint = 31;

    // when no differences are allowed a direct comparision is sufficient
    if (score_cutoff == 0) return s1 != s2;

    // at least length difference insertions/deletions required
    if (score_cutoff < (s1.size() - s2.size())) return score_cutoff + 1;

    /* common affix does not effect Levenshtein distance */
    remove_common_affix(s1, s2);
    if (s1.empty() || s2.empty()) return s1.size() + s2.size();

    if (score_cutoff < 4) return levenshtein_mbleven2018(s1, s2, score_cutoff);

    // todo could safe up to 25% even without score_cutoff when ignoring irrelevant paths
    // in the upper and lower corner
    size_t full_band = std::min(s1.size(), 2 * score_cutoff + 1);

    /* when the short strings has less then 65 elements Hyyrös' algorithm can be used */
    if (s2.size() < 65)
        return levenshtein_hyrroe2003<false, false>(PatternMatchVector(s2), s2.size(), s1, score_cutoff).dist;
    else if (full_band <= 64)
        return levenshtein_hyrroe2003_small_band<false>(s1, s2, score_cutoff).dist;
    else {
        size_t lv_dist = 0;
        if (levenshtein_try_landau_vishkin(s1, s2, score_cutoff, lv_dist)) return lv_dist;

        BlockPatternMatchVector PM(s1);
        while (score_hint < score_cutoff) {
            // todo use small band implementation if possible
            size_t score = levenshtein_hyrroe2003_block<false, false>(PM, s1.size(), s2, score_hint).dist;

            if (score <= score_hint) return score;

            if (std::numeric_limits<size_t>::max() / 2 < score_hint) break;

            score_hint *= 2;
        }

        return levenshtein_hyrroe2003_block<false, false>(PM, s1.size(), s2, score_cutoff).dist;
    }
}

/**
 * @brief recover alignment from bitparallel Levenshtein matrix
 */
template <typename InputIt1, typename InputIt2>
void recover_alignment(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                       const LevenshteinResult<true, false>& matrix, size_t src_pos, size_t dest_pos,
                       size_t editop_pos)
{
    size_t dist = matrix.dist;
    size_t col = s1.size();
    size_t row = s2.size();

    while (row && col) {
        /* Deletion */
        if (matrix.VP.test_bit(row - 1, col - 1)) {
            assert(dist > 0);
            dist--;
            col--;
            editops[editop_pos + dist].type = EditType::Delete;
            editops[editop_pos + dist].src_pos = col + src_pos;
            editops[editop_pos + dist].dest_pos = row + dest_pos;
        }
        else {
            row--;

            /* Insertion */
            if (row && matrix.VN.test_bit(row - 1, col - 1)) {
                assert(dist > 0);
                dist--;
                editops[editop_pos + dist].type = EditType::Insert;
                editops[editop_pos + dist].src_pos = col + src_pos;
                editops[editop_pos + dist].dest_pos = row + dest_pos;
            }
            /* Match/Mismatch */
            else {
                col--;

                /* Replace (Matches are not recorded) */
                if (!char_equal(s1[col], s2[row])) {
                    assert(dist > 0);
                    dist--;
                    editops[editop_pos + dist].type = EditType::Replace;
                    editops[editop_pos + dist].src_pos = col + src_pos;
                    editops[editop_pos + dist].dest_pos = row + dest_pos;
                }
            }
        }
    }

    while (col) {
        dist--;
        col--;
        editops[editop_pos + dist].type = EditType::Delete;
        editops[editop_pos + dist].src_pos = col + src_pos;
        editops[editop_pos + dist].dest_pos = row + dest_pos;
    }

    while (row) {
        dist--;
        row--;
        editops[editop_pos + dist].type = EditType::Insert;
        editops[editop_pos + dist].src_pos = col + src_pos;
        editops[editop_pos + dist].dest_pos = row + dest_pos;
    }
}

template <typename InputIt1, typename InputIt2>
void levenshtein_align(Editops& editops, const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                       size_t max = std::numeric_limits<size_t>::max(), size_t src_pos = 0,
                       size_t dest_pos = 0, size_t editop_pos = 0)
{
    /* upper bound */
    max = std::min(max, std::max(s1.size(), s2.size()));
    size_t full_band = std::min(s1.size(), 2 * max + 1);

    LevenshteinResult<true, false> matrix;
    if (s1.empty() || s2.empty())
        matrix.dist = s1.size() + s2.size();
    else if (s1.size() <= 64)
        matrix = levenshtein_hyrroe2003<true, false>(PatternMatchVector(s1), s1.size(), s2);
    else if (full_band <= 64)
        matrix = levenshtein_hyrroe2003_small_band<true>(s1, s2, max);
    else
        matrix = levenshtein_hyrroe2003_block<true, false>(BlockPatternMatchVector(s1), s1.size(), s2, max);

    assert(matrix.dist <= max);
    if (matrix.dist != 0) {
        if (editops.size() == 0) editops.resize(matrix.dist);

        recover_alignment(editops, s1, s2, matrix, src_pos, dest_pos, editop_pos);
    }
}

template <typename InputIt2>
LevenshteinResult<false, true> levenshtein_row(const BlockPatternMatchVector& PM, size_t len1,
                                               const Range<InputIt2>& s2, size_t max, size_t stop_row)
{
    return levenshtein_hyrroe2003_block<false, true>(PM, len1, s2, max, stop_row);
}

template <typename InputIt1, typename InputIt2>
size_t levenshtein_distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                            LevenshteinWeightTable weights = {1, 1, 1},
                            size_t score_cutoff = std::numeric_limits<size_t>::max(),
                            size_t score_hint = std::numeric_limits<size_t>::max())
{
    levenshtein_check_weights(s1.size(), s2.size(), weights);

    if (weights.insert_cost == weights.delete_cost) {
        /* when insertions + deletions operations are free there can not be any edit distance */
        if (weights.insert_cost == 0) return 0;

        /* uniform Levenshtein multiplied with the common factor */
        if (weights.insert_cost == weights.replace_cost) {
            // score_cutoff can make use of the common divisor of the three weights
            size_t new_score_cutoff = ceil_div(score_cutoff, weights.insert_cost);
            size_t new_score_hint = ceil_div(score_hint, weights.insert_cost);
            size_t distance = uniform_levenshtein_distance(s1, s2, new_score_cutoff, new_score_hint);
            distance *= weights.insert_cost;
            return (distance <= score_cutoff) ? distance : score_cutoff + 1;
        }
    }

    /*
     * when replace_cost >= insert_cost + delete_cost no substitutions are performed
     * (a substitution can always be replaced by a deletion + insertion),
     * so the distance only depends on the length of the LCS
     */
    if (weights.replace_cost >= weights.insert_cost + weights.delete_cost) {
        size_t lcs_cutoff = levenshtein_no_replace_lcs_cutoff(s1.size(), s2.size(), weights, score_cutoff);
        size_t lcs_sim = lcs_seq_similarity(s1, s2, lcs_cutoff);
        return levenshtein_no_replace_dist(s1.size(), s2.size(), lcs_sim, weights, score_cutoff);
    }

    return generalized_levenshtein_distance(s1, s2, weights, score_cutoff);
}

struct HirschbergPos {
    size_t left_score;
    size_t right_score;
    size_t s1_mid;
    size_t s2_mid;
};

/**
 * @param max initial upper bound for the distance. When the distance is larger, the bound is doubled until
 * it is large enough, so max only affects the runtime and not the result.
 */
template <typename InputIt1, typename InputIt2>
HirschbergPos find_hirschberg_pos(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                                  size_t max = std::numeric_limits<size_t>::max())
{
    assert(s1.size() > 1);
    assert(s2.size() > 1);

    size_t left_size = s2.size() / 2;
    size_t right_size = s2.size() - left_size;
    size_t s1_len = s1.size();

    /* the pattern match vectors do not depend on max, so they are reused when max needs to be increased */
    BlockPatternMatchVector PM_left(s1);
    BlockPatternMatchVector PM_right(s1.reversed());
    auto s2_rev = s2.reversed();

    // todo: we could avoid this allocation by counting up the right score twice
    // not sure whats faster though
    std::vector<size_t> right_scores;

    /* upper bound of the distance, so there is no need for a larger band */
    size_t upper_bound = std::max(s1_len, s2.size());

    while (true) {
        max = std::min(max, upper_bound);

        HirschbergPos hpos = {};
        hpos.s2_mid = left_size;
        size_t best_score = std::numeric_limits<size_t>::max();

        auto right_row = levenshtein_row(PM_right, s1_len, s2_rev, max, right_size - 1);
        if (right_row.dist > max) {
            max *= 2;
            continue;
        }

        auto left_row = levenshtein_row(PM_left, s1_len, s2, max, left_size - 1);
        if (left_row.dist > max) {
            max *= 2;
            continue;
        }

        size_t right_first_pos = right_row.first_block * 64;
        size_t right_last_pos = std::min(s1_len, right_row.last_block * 64 + 64);

        right_scores.assign(right_last_pos - right_first_pos + 1, 0);
        assume(right_scores.size() != 0);
        assume(right_scores.data() != nullptr);
        right_scores[0] = right_row.prev_score;

        for (size_t i = right_first_pos; i < right_last_pos; ++i) {
            size_t col_pos = i % 64;
            size_t col_word = i / 64;
            uint64_t col_mask = UINT64_C(1) << col_pos;

            right_scores[i - right_first_pos + 1] = right_scores[i - right_first_pos];
            right_scores[i - right_first_pos + 1] -= bool(right_row.vecs[col_word].VN & col_mask);
            right_scores[i - right_first_pos + 1] += bool(right_row.vecs[col_word].VP & col_mask);
        }

        auto left_first_pos = left_row.first_block * 64;
        auto left_last_pos = std::min(s1_len, left_row.last_block * 64 + 64);

        size_t left_score = left_row.prev_score;
        // take boundary into account
        if (s1_len >= left_first_pos + right_first_pos) {
            size_t right_index = s1_len - left_first_pos - right_first_pos;
            if (right_index < right_scores.size()) {
                best_score = right_scores[right_index] + left_score;
                hpos.left_score = left_score;
                hpos.right_score = right_scores[right_index];
                hpos.s1_mid = left_first_pos;
            }
        }

        for (size_t i = left_first_pos; i < left_last_pos; ++i) {
            size_t col_pos = i % 64;
            size_t col_word = i / 64;
            uint64_t col_mask = UINT64_C(1) << col_pos;

            left_score -= bool(left_row.vecs[col_word].VN & col_mask);
            left_score += bool(left_row.vecs[col_word].VP & col_mask);

            if (s1_len < i + 1 + right_first_pos) continue;

            size_t right_index = s1_len - i - 1 - right_first_pos;
            if (right_index >= right_scores.size()) continue;

            if (right_scores[right_index] + left_score < best_score) {
                best_score = right_scores[right_index] + left_score;
                hpos.left_score = left_score;
                hpos.right_score = right_scores[right_index];
                hpos.s1_mid = i + 1;
            }
        }

        if (best_score > max) {
            max *= 2;
            continue;
        }

        assert(levenshtein_distance(s1, s2) == best_score);
        return hpos;
    }
}

template <typename InputIt1, typename InputIt2>
void levenshtein_align_hirschberg(Editops& editops, Range<InputIt1> s1, Range<InputIt2> s2,
                                  size_t src_pos = 0, size_t dest_pos = 0, size_t editop_pos = 0,
                                  size_t max = std::numeric_limits<size_t>::max(), bool max_is_guess = false)
{
    /* prefix and suffix are no-ops, which do not need to be added to the editops */
    StringAffix affix = remove_common_affix(s1, s2);
    src_pos += affix.prefix_len;
    dest_pos += affix.prefix_len;

    max = std::min(max, std::max(s1.size(), s2.size()));
    size_t full_band = std::min(s1.size(), 2 * max + 1);

    size_t matrix_size = saturating_mul(2, full_band, s2.size()) / 8;
    if (s1.size() < 65 || s2.size() < 10) {
        /* a band does not help for tiny inputs, so a guess is not required */
        levenshtein_align(editops, s1, s2, std::max(s1.size(), s2.size()), src_pos, dest_pos, editop_pos);
    }
    else if (!max_is_guess && matrix_size < 1024 * 1024) {
        levenshtein_align(editops, s1, s2, max, src_pos, dest_pos, editop_pos);
    }
    /* Hirschbergs algorithm */
    else {
        auto hpos = find_hirschberg_pos(s1, s2, max);

        if (editops.size() == 0) editops.resize(hpos.left_score + hpos.right_score);

        levenshtein_align_hirschberg(editops, s1.subseq(0, hpos.s1_mid), s2.subseq(0, hpos.s2_mid), src_pos,
                                     dest_pos, editop_pos, hpos.left_score);
        levenshtein_align_hirschberg(editops, s1.subseq(hpos.s1_mid), s2.subseq(hpos.s2_mid),
                                     src_pos + hpos.s1_mid, dest_pos + hpos.s2_mid,
                                     editop_pos + hpos.left_score, hpos.right_score);
    }
}

class Levenshtein : public DistanceBase<Levenshtein, size_t, 0, std::numeric_limits<int64_t>::max(),
                                        LevenshteinWeightTable> {
    friend DistanceBase<Levenshtein, size_t, 0, std::numeric_limits<int64_t>::max(), LevenshteinWeightTable>;
    friend NormalizedMetricBase<Levenshtein, LevenshteinWeightTable>;

    template <typename InputIt1, typename InputIt2>
    static size_t maximum(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                          LevenshteinWeightTable weights)
    {
        return levenshtein_maximum(s1.size(), s2.size(), weights);
    }

    template <typename InputIt1, typename InputIt2>
    static size_t _distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                            LevenshteinWeightTable weights, size_t score_cutoff, size_t score_hint)
    {
        return levenshtein_distance(s1, s2, weights, score_cutoff, score_hint);
    }
};

template <typename InputIt1, typename InputIt2>
Editops uniform_levenshtein_editops(const Range<InputIt1>& s1, const Range<InputIt2>& s2, size_t score_hint)
{
    Editops editops;
    if (score_hint < 31) score_hint = 31;

    size_t max = std::max(s1.size(), s2.size());
    /* A useful score_hint is only used as a guess for the band, which Hirschbergs algorithm grows when it
     * is too small. A hint close to the maximum is ignored, since it saves too little runtime. For short
     * strings the full matrix is faster than searching for the band, so the hint must be much smaller
     * (and is ignored below full_matrix_len). Below pre_pass_len calculating the distance first is faster
     * than guessing. The constants are based on benchmarks. */
    static constexpr size_t full_matrix_len = 256;
    static constexpr size_t short_len = 1000;
    static constexpr size_t pre_pass_len = 750;
    size_t hint_ratio = max < short_len ? 8 : 2;
    bool max_is_guess = false;
    if (max >= full_matrix_len && score_hint <= (max - 1) / hint_ratio) {
        if (max < pre_pass_len) {
            /* the real distance is cheap to find for short strings, so there is no need to guess it */
            max = Levenshtein::distance(s1, s2, {1, 1, 1}, max, score_hint);
        }
        else {
            max = score_hint;
            max_is_guess = true;
        }
    }

    levenshtein_align_hirschberg(editops, s1, s2, 0, 0, 0, max, max_is_guess);

    editops.set_src_len(s1.size());
    editops.set_dest_len(s2.size());
    return editops;
}

/**
 * @brief Alignment for arbitrary weights using the full Wagner-Fischer matrix (O(len1 * len2) memory).
 *
 * When several alignments are optimal, matches are preferred over deletions, deletions over insertions and
 * insertions over replacements. Operations with a cost of 0 are recorded like any other operation, so the
 * number of editops is not necessarily the distance.
 */
template <typename InputIt1, typename InputIt2>
Editops generalized_levenshtein_editops(Range<InputIt1> s1, Range<InputIt2> s2,
                                        LevenshteinWeightTable weights)
{
    const size_t ins = weights.insert_cost;
    const size_t del = weights.delete_cost;
    const size_t rep = weights.replace_cost;

    const size_t src_len = s1.size();
    const size_t dest_len = s2.size();

    /* common affix does not effect the alignment */
    size_t prefix = remove_common_prefix(s1, s2);
    remove_common_suffix(s1, s2);

    const size_t len1 = s1.size();
    const size_t len2 = s2.size();
    const size_t cols = len2 + 1;

    /* D(i, j) = cost of turning s1[:i] into s2[:j] */
    std::vector<size_t> D(checked_mul(checked_add(len1, 1), cols));
    for (size_t j = 0; j <= len2; ++j)
        D[j] = j * ins;

    for (size_t i = 1; i <= len1; ++i) {
        D[i * cols] = i * del;
        for (size_t j = 1; j <= len2; ++j) {
            size_t diag = D[(i - 1) * cols + j - 1] + (char_equal(s1[i - 1], s2[j - 1]) ? 0 : rep);
            size_t cur = std::min(D[(i - 1) * cols + j] + del, D[i * cols + j - 1] + ins);
            D[i * cols + j] = std::min(cur, diag);
        }
    }

    Editops editops;
    size_t i = len1;
    size_t j = len2;
    while (i && j) {
        size_t cur = D[i * cols + j];
        if (char_equal(s1[i - 1], s2[j - 1]) && cur == D[(i - 1) * cols + j - 1]) {
            --i;
            --j;
        }
        else if (cur == D[(i - 1) * cols + j] + del) {
            --i;
            editops.push_back(EditOp(EditType::Delete, i + prefix, j + prefix));
        }
        else if (cur == D[i * cols + j - 1] + ins) {
            --j;
            editops.push_back(EditOp(EditType::Insert, i + prefix, j + prefix));
        }
        else {
            --i;
            --j;
            editops.push_back(EditOp(EditType::Replace, i + prefix, j + prefix));
        }
    }

    while (i) {
        --i;
        editops.push_back(EditOp(EditType::Delete, i + prefix, j + prefix));
    }

    while (j) {
        --j;
        editops.push_back(EditOp(EditType::Insert, i + prefix, j + prefix));
    }

    /* the alignment was recovered from the end to the start */
    editops = editops.reverse();
    editops.set_src_len(src_len);
    editops.set_dest_len(dest_len);
    return editops;
}

template <typename InputIt1, typename InputIt2>
Editops levenshtein_editops(const Range<InputIt1>& s1, const Range<InputIt2>& s2,
                            LevenshteinWeightTable weights, size_t score_hint)
{
    levenshtein_check_weights(s1.size(), s2.size(), weights);

    /* a replacement is never cheaper than a deletion + insertion, so only insertions/deletions are used */
    if (weights.replace_cost >= weights.insert_cost + weights.delete_cost)
        return lcs_seq_editops(s1, s2, score_hint);

    /* uniform weights behave like the unweighted Levenshtein distance */
    if (weights.insert_cost == weights.delete_cost && weights.insert_cost == weights.replace_cost)
        return uniform_levenshtein_editops(s1, s2, score_hint);

    return generalized_levenshtein_editops(s1, s2, weights);
}

} // namespace detail
} // namespace rapidfuzz
