/* SPDX-License-Identifier: MIT */
/* Copyright © 2021-present Max Bachmann */

#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/seaweed.hpp"
#include "rapidfuzz/details/simd.hpp"
#include <limits>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <sys/types.h>
#include <vector>

namespace rapidfuzz {

namespace detail {
/* the cached scorers do not expose their pattern match vector */
struct PatternMatchAccess {
    template <typename CharT1>
    static const BlockPatternMatchVector& get(const CachedIndel<CharT1>& scorer)
    {
        return scorer.scorer.PM;
    }
};
} // namespace detail

namespace fuzz {

/**********************************************
 *                  ratio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    return ratio(detail::make_range(first1, last1), detail::make_range(first2, last2), score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double ratio(const Sentence1& s1, const Sentence2& s2, const double score_cutoff)
{
    auto r1 = detail::make_range(s1);
    auto r2 = detail::make_range(s2);
    size_t lensum = r1.size() + r2.size();
    size_t dist = indel_distance(r1, r2, detail::cutoff_percent_to_dist(lensum, score_cutoff));
    return fuzz_detail::norm_distance(dist, lensum, score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                       double score_hint) const
{
    return similarity(detail::make_range(first2, last2), score_cutoff, score_hint);
}

template <typename CharT1>
template <typename Sentence2>
double CachedRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double score_hint) const
{
    auto r2 = detail::make_range(s2);
    size_t lensum = s1_len + r2.size();
    size_t dist = cached_indel.distance(r2, detail::cutoff_percent_to_dist(lensum, score_cutoff),
                                        detail::cutoff_percent_to_dist(lensum, score_hint));
    return fuzz_detail::norm_distance(dist, lensum, score_cutoff);
}

/**********************************************
 *              partial_ratio
 *********************************************/

namespace fuzz_detail {

static inline size_t score_cutoff_to_distance(double score_cutoff, size_t lensum)
{
    return rapidfuzz::detail::cutoff_percent_to_dist(lensum, score_cutoff);
}

/* uint64_t -> size_t. A template, so -Wuseless-cast does not complain on platforms where they are the same */
template <typename T>
static inline size_t narrow_to_size(T value)
{
    return static_cast<size_t>(value);
}

/*
 * Visits the candidates of partial_ratio in a fixed order and returns the best alignment. The
 * similarity of a candidate is delegated to a provider, so the order (and therefore the chosen
 * alignment on ties) is identical no matter how the similarities are calculated:
 *   provider.window_distance(i)         indel distance of s2[i:i+len1] to s1
 *   provider.prefix_distance(i, max)    indel distance of s2[0:i] to s1 (any value > max if it is above max)
 *   provider.suffix_distance(i, max)    indel distance of s2[i:] to s1  (any value > max if it is above max)
 * Candidates are compared as the fractions dist / lensum with integer arithmetic only, so the result does
 * not depend on the floating point precision of the platform. The ratio is only
 * calculated once for the best candidate.
 */
template <typename Provider>
ScoreAlignment<double> partial_ratio_search(size_t len1, size_t len2, Provider& provider, double score_cutoff)
{
    ScoreAlignment<double> res;
    res.src_start = 0;
    res.src_end = len1;
    res.dest_start = 0;
    res.dest_end = len1;

    /* best candidate so far as the fraction best_dist / best_len. best_len == 0 means none was found */
    size_t best_dist = 0;
    size_t best_len = 0;

    if (len2 > len1) {
        /* cutoff_dist is exclusive: only a window with a smaller distance is an improvement */
        size_t cutoff_dist = rapidfuzz::detail::cutoff_percent_to_dist(len1 * 2, score_cutoff) + 1;
        constexpr size_t unknown = std::numeric_limits<size_t>::max();

        /* A range of windows [first, second] with the distances of its end points, once they are known.
         * The distances are passed down to the sub ranges instead of being kept in an array with one entry
         * per window, since that array alone costs more than the whole search in typical cases. A range is
         * only split into a left and a right range at once, so a left range hands the distance of its
         * center (its second window) to the range that follows it. */
        struct WindowRange {
            size_t first;
            size_t second;
            size_t first_dist;
            size_t second_dist;
        };
        std::vector<WindowRange> windows;
        std::vector<WindowRange> new_windows;
        /* a level of the search rarely has more than about a thousand ranges (1180 at most for a haystack of
         * 12800 random characters). Reserving them at once avoids a series of growing reallocations. */
        windows.reserve(std::min<size_t>(len2 - len1, 1024));
        new_windows.reserve(std::min<size_t>(len2 - len1, 1024));
        windows.push_back({0, len2 - len1 - 1, unknown, unknown});

        while (!windows.empty()) {
            for (size_t k = 0; k < windows.size(); ++k) {
                WindowRange window = windows[k];
                if (window.first_dist == unknown) {
                    window.first_dist = provider.window_distance(window.first);
                    if (window.first_dist < cutoff_dist) {
                        cutoff_dist = best_dist = window.first_dist;
                        best_len = len1 * 2;
                        res.dest_start = window.first;
                        res.dest_end = window.first + len1;
                        if (best_dist == 0) {
                            res.score = 100;
                            return res;
                        }
                    }
                }
                if (window.second_dist == unknown) {
                    window.second_dist = provider.window_distance(window.second);
                    if (window.second_dist < cutoff_dist) {
                        cutoff_dist = best_dist = window.second_dist;
                        best_len = len1 * 2;
                        res.dest_start = window.second;
                        res.dest_end = window.second + len1;
                        if (best_dist == 0) {
                            res.score = 100;
                            return res;
                        }
                    }
                    /* the center of a split range is the second window of the left and the first of the right
                     * range. Only the initial range has no right neighbor, but it is not split from one. */
                    if (k % 2 == 0 && k + 1 < windows.size() && windows[k + 1].first == window.second)
                        windows[k + 1].first_dist = window.second_dist;
                }

                size_t cell_diff = window.second - window.first;
                if (cell_diff == 1) continue;

                /* find the minimum score possible in the range first <-> last */
                size_t known_edits = detail::abs_diff(window.first_dist, window.second_dist);
                /* half of the cells that are not needed for known_edits can lead to a better score */
                size_t max_score_improvement = (cell_diff - known_edits / 2) / 2 * 2;
                ptrdiff_t min_score =
                    static_cast<ptrdiff_t>(std::min(window.first_dist, window.second_dist)) -
                    static_cast<ptrdiff_t>(max_score_improvement);
                if (min_score < static_cast<ptrdiff_t>(cutoff_dist)) {
                    size_t center = cell_diff / 2;
                    new_windows.push_back({window.first, window.first + center, window.first_dist, unknown});
                    new_windows.push_back(
                        {window.first + center, window.second, unknown, window.second_dist});
                }
            }

            std::swap(windows, new_windows);
            new_windows.clear();
        }
    }

    /* largest distance a candidate with the given lensum may have to be an improvement */
    auto max_dist_for = [&](size_t lensum) -> size_t {
        if (best_len == 0) {
            /* a score of 0 is not an improvement */
            return std::min(rapidfuzz::detail::cutoff_percent_to_dist(lensum, score_cutoff), lensum - 1);
        }
        /* dist / lensum < best_dist / best_len  <=>  dist * best_len < best_dist * lensum */
        /* 64 bit, since the product overflows a 32 bit size_t for long strings */
        return narrow_to_size((static_cast<uint64_t>(best_dist) * lensum - 1) / best_len);
    };

    /* iterate from the longest prefix down, so an exact match (len1 == len2) is found immediately.
     * For len2 > len1 the prefix of length len1 was already handled by the window search. */
    size_t prefix_start = (len2 > len1) ? len1 - 1 : len1;
    for (size_t i = prefix_start; i > 0; --i) {
        size_t lensum = len1 + i;
        size_t max_dist = max_dist_for(lensum);
        size_t dist = provider.prefix_distance(i, max_dist);
        if (dist <= max_dist) {
            best_dist = dist;
            best_len = lensum;
            res.dest_start = 0;
            res.dest_end = i;
            if (dist == 0) {
                res.score = 100.0;
                return res;
            }
        }
    }

    /* for len1 == len2 the full string was already checked in the prefix loop */
    size_t suffix_start = (len2 > len1) ? len2 - len1 : 1;
    for (size_t i = suffix_start; i < len2; ++i) {
        size_t lensum = len1 + len2 - i;
        size_t max_dist = max_dist_for(lensum);
        size_t dist = provider.suffix_distance(i, max_dist);
        if (dist <= max_dist) {
            best_dist = dist;
            best_len = lensum;
            res.dest_start = i;
            res.dest_end = len2;
            if (dist == 0) {
                res.score = 100.0;
                return res;
            }
        }
    }

    if (best_len != 0) {
        res.score = fuzz_detail::norm_distance(best_dist, best_len, score_cutoff);
    }

    return res;
}

/* calculates every candidate with the bit-parallel Indel implementation */
template <typename InputIt1, typename InputIt2, typename CachedCharT1>
struct DirectPartialRatioProvider {
    const detail::Range<InputIt2>& s2;
    size_t len1;
    const CachedRatio<CachedCharT1>& cached_ratio;

    template <typename CharT>
    bool s1_contains(CharT ch) const
    {
        const auto& PM = detail::PatternMatchAccess::get(cached_ratio.cached_indel);
        for (size_t block = 0; block < PM.size();) {
            const uint64_t* PM_row = PM.get_row(block, ch);
            size_t end = PM.size();
            RAPIDFUZZ_IF_CONSTEXPR (!detail::BlockPatternMatchVector::extended_ascii_only<CharT>())
                end = std::min(end, block + detail::BlockPatternMatchVector::group_size);

            for (; block < end; ++block)
                if (*PM_row++) return true;
        }
        return false;
    }

    size_t window_distance(size_t i) const
    {
        auto first = s2.begin() + static_cast<ptrdiff_t>(i);
        return cached_ratio.cached_indel.distance(
            detail::make_range(first, first + static_cast<ptrdiff_t>(len1)));
    }

    size_t prefix_distance(size_t i, size_t max_dist) const
    {
        auto subseq = detail::make_range(s2.begin(), s2.begin() + static_cast<ptrdiff_t>(i));
        if (!s1_contains(subseq.back())) return max_dist + 1;
        return cached_ratio.cached_indel.distance(subseq, max_dist);
    }

    size_t suffix_distance(size_t i, size_t max_dist) const
    {
        auto subseq = detail::make_range(s2.begin() + static_cast<ptrdiff_t>(i), s2.end());
        if (!s1_contains(subseq.front())) return max_dist + 1;
        return cached_ratio.cached_indel.distance(subseq, max_dist);
    }
};

/* looks the candidates up in the semi-local LCS */
template <typename T>
class SeaweedPartialRatioProvider {
public:
    template <typename InputIt1, typename InputIt2>
    SeaweedPartialRatioProvider(const detail::Range<InputIt1>& s1, const detail::Range<InputIt2>& s2)
        : lcs(s1, s2), len1(s1.size()), len2(s2.size())
    {}

    size_t window_distance(size_t i) const
    {
        return 2 * (len1 - lcs.window_lcs(i));
    }

    size_t prefix_distance(size_t i, size_t) const
    {
        return len1 + i - 2 * lcs.prefix_lcs(i);
    }

    size_t suffix_distance(size_t i, size_t) const
    {
        return len1 + len2 - i - 2 * lcs.suffix_lcs(i);
    }

private:
    detail::SeaweedLcs<T> lcs;
    size_t len1;
    size_t len2;
};

/* Seaweed needs O(len1 * len2) time for any input. The bit-parallel search is faster for short needles and
 * for similar text, but on text without a good match it evaluates nearly every window and grows cubically
 * with the needle length.
 *
 * Break even points measured on random text: with SIMD, seaweed wins from about 16-48 characters
 * (depending on the haystack length) and always from 192 characters on. Without SIMD the comb is much
 * slower, so it only wins for long needles in short haystacks. */
static inline bool use_seaweed(size_t len1, size_t len2)
{
#ifdef RAPIDFUZZ_SIMD
    if (len1 >= 192) return true;
    using Traits = detail::SeaweedTraits<detail::SeaweedStrand16>;
    size_t min_len1 = (len2 < 2 * len1) ? 48 : (len2 < 4 * len1) ? 24 : 16;
    size_t max_ratio = (len1 <= Traits::register_rows()) ? 200 : len1 * Traits::lanes() / 16;
    return len1 >= min_len1 && len2 <= len1 * max_ratio;
#else
    return len1 >= 192 && len2 / len1 <= len1 / 128;
#endif
}

template <typename T, typename InputIt1, typename InputIt2>
ScoreAlignment<double> partial_ratio_seaweed_impl(const detail::Range<InputIt1>& s1,
                                                  const detail::Range<InputIt2>& s2, double score_cutoff)
{
    SeaweedPartialRatioProvider<T> provider(s1, s2);
    return partial_ratio_search(s1.size(), s2.size(), provider, score_cutoff);
}

template <typename InputIt1, typename InputIt2>
bool partial_ratio_seaweed(const detail::Range<InputIt1>& s1, const detail::Range<InputIt2>& s2,
                           double score_cutoff, ScoreAlignment<double>& res)
{
    size_t len1 = s1.size();
    size_t len2 = s2.size();

    if (!use_seaweed(len1, len2)) return false;

    /* The strands are numbered 0 .. len1 + len2 - 1. They are stored in 16 bit lanes when they fit, since
     * that doubles the number of cells per vector. */
    uint64_t strands = static_cast<uint64_t>(len1) + static_cast<uint64_t>(len2);
    if (strands < detail::SeaweedTraits<detail::SeaweedStrand16>::max_strands()) {
        res = partial_ratio_seaweed_impl<detail::SeaweedStrand16>(s1, s2, score_cutoff);
        return true;
    }
    if (strands < detail::SeaweedTraits<detail::SeaweedStrand32>::max_strands()) {
        res = partial_ratio_seaweed_impl<detail::SeaweedStrand32>(s1, s2, score_cutoff);
        return true;
    }
    return false;
}

template <typename InputIt1, typename InputIt2, typename CachedCharT1>
ScoreAlignment<double> partial_ratio_impl(const detail::Range<InputIt1>& s1,
                                          const detail::Range<InputIt2>& s2,
                                          const CachedRatio<CachedCharT1>& cached_ratio, double score_cutoff)
{
    ScoreAlignment<double> res;
    if (partial_ratio_seaweed(s1, s2, score_cutoff, res)) return res;

    DirectPartialRatioProvider<InputIt1, InputIt2, CachedCharT1> provider{s2, s1.size(), cached_ratio};
    return partial_ratio_search(s1.size(), s2.size(), provider, score_cutoff);
}

template <typename InputIt1, typename InputIt2, typename CharT1 = iter_value_t<InputIt1>>
ScoreAlignment<double> partial_ratio_impl(const detail::Range<InputIt1>& s1,
                                          const detail::Range<InputIt2>& s2, double score_cutoff)
{
    ScoreAlignment<double> res;
    if (partial_ratio_seaweed(s1, s2, score_cutoff, res)) return res;

    CachedRatio<CharT1> cached_ratio(s1);
    return partial_ratio_impl(s1, s2, cached_ratio, score_cutoff);
}

} // namespace fuzz_detail

template <typename InputIt1, typename InputIt2>
ScoreAlignment<double> partial_ratio_alignment(InputIt1 first1, InputIt1 last1, InputIt2 first2,
                                               InputIt2 last2, double score_cutoff)
{
    size_t len1 = static_cast<size_t>(std::distance(first1, last1));
    size_t len2 = static_cast<size_t>(std::distance(first2, last2));

    if (len1 > len2) {
        ScoreAlignment<double> result = partial_ratio_alignment(first2, last2, first1, last1, score_cutoff);
        std::swap(result.src_start, result.dest_start);
        std::swap(result.src_end, result.dest_end);
        return result;
    }

    if (score_cutoff > 100) return ScoreAlignment<double>(0, 0, len1, 0, len1);

    if (!len1 || !len2)
        return ScoreAlignment<double>(static_cast<double>(len1 == len2) * 100.0, 0, len1, 0, len1);

    auto s1 = detail::make_range(first1, last1);
    auto s2 = detail::make_range(first2, last2);

    auto alignment = fuzz_detail::partial_ratio_impl(s1, s2, score_cutoff);
    if (alignment.score != 100 && s1.size() == s2.size()) {
        score_cutoff = std::max(score_cutoff, alignment.score);
        auto alignment2 = fuzz_detail::partial_ratio_impl(s2, s1, score_cutoff);
        if (alignment2.score > alignment.score) {
            std::swap(alignment2.src_start, alignment2.dest_start);
            std::swap(alignment2.src_end, alignment2.dest_end);
            return alignment2;
        }
    }

    return alignment;
}

template <typename Sentence1, typename Sentence2>
ScoreAlignment<double> partial_ratio_alignment(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return partial_ratio_alignment(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2),
                                   detail::to_end(s2), score_cutoff);
}

template <typename InputIt1, typename InputIt2>
double partial_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    return partial_ratio_alignment(first1, last1, first2, last2, score_cutoff).score;
}

template <typename Sentence1, typename Sentence2>
double partial_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return partial_ratio_alignment(s1, s2, score_cutoff).score;
}

template <typename CharT1>
template <typename InputIt1>
CachedPartialRatio<CharT1>::CachedPartialRatio(InputIt1 first1, InputIt1 last1)
    : s1(first1, last1), cached_ratio(first1, last1)
{}

template <typename CharT1>
template <typename InputIt2>
double CachedPartialRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                              double) const
{
    size_t len1 = s1.size();
    size_t len2 = static_cast<size_t>(std::distance(first2, last2));

    if (len1 > len2)
        return partial_ratio(detail::to_begin(s1), detail::to_end(s1), first2, last2, score_cutoff);

    if (score_cutoff > 100) return 0;

    if (!len1 || !len2) return static_cast<double>(len1 == len2) * 100.0;

    auto s1_ = detail::make_range(s1);
    auto s2 = detail::make_range(first2, last2);

    double score = fuzz_detail::partial_ratio_impl(s1_, s2, cached_ratio, score_cutoff).score;
    if (score != 100 && s1_.size() == s2.size()) {
        score_cutoff = std::max(score_cutoff, score);
        double score2 = fuzz_detail::partial_ratio_impl(s2, s1_, score_cutoff).score;
        if (score2 > score) return score2;
    }

    return score;
}

template <typename CharT1>
template <typename Sentence2>
double CachedPartialRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *             token_sort_ratio
 *********************************************/
template <typename InputIt1, typename InputIt2>
double token_sort_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    return ratio(detail::sorted_split(first1, last1).join(), detail::sorted_split(first2, last2).join(),
                 score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double token_sort_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return token_sort_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2),
                            detail::to_end(s2), score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedTokenSortRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                                double) const
{
    if (score_cutoff > 100) return 0;

    return cached_ratio.similarity(detail::sorted_split(first2, last2).join(), score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedTokenSortRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *          partial_token_sort_ratio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double partial_token_sort_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    return partial_ratio(detail::sorted_split(first1, last1).join(),
                         detail::sorted_split(first2, last2).join(), score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double partial_token_sort_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return partial_token_sort_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2),
                                    detail::to_end(s2), score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedPartialTokenSortRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                                       double) const
{
    if (score_cutoff > 100) return 0;

    return cached_partial_ratio.similarity(detail::sorted_split(first2, last2).join(), score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedPartialTokenSortRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *               token_set_ratio
 *********************************************/

namespace fuzz_detail {
template <typename InputIt1, typename InputIt2>
double token_set_ratio(const rapidfuzz::detail::SplittedSentenceView<InputIt1>& tokens_a,
                       const rapidfuzz::detail::SplittedSentenceView<InputIt2>& tokens_b,
                       const double score_cutoff)
{
    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (tokens_a.empty() || tokens_b.empty()) return 0;

    auto decomposition = detail::set_decomposition(tokens_a, tokens_b);
    auto intersect = decomposition.intersection;
    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    // one sentence is part of the other one
    if (!intersect.empty() && (diff_ab.empty() || diff_ba.empty())) return 100;

    auto diff_ab_joined = diff_ab.join();
    auto diff_ba_joined = diff_ba.join();

    size_t ab_len = diff_ab_joined.size();
    size_t ba_len = diff_ba_joined.size();
    size_t sect_len = intersect.length();

    // string length sect+ab <-> sect and sect+ba <-> sect
    size_t sect_ab_len = sect_len + bool(sect_len) + ab_len;
    size_t sect_ba_len = sect_len + bool(sect_len) + ba_len;

    double result = 0;
    size_t cutoff_distance = score_cutoff_to_distance(score_cutoff, sect_ab_len + sect_ba_len);
    size_t dist = indel_distance(diff_ab_joined, diff_ba_joined, cutoff_distance);

    if (dist <= cutoff_distance) result = norm_distance(dist, sect_ab_len + sect_ba_len, score_cutoff);

    // exit early since the other ratios are 0
    if (!sect_len) return result;

    // levenshtein distance sect+ab <-> sect and sect+ba <-> sect
    // since only sect is similar in them the distance can be calculated based on
    // the length difference
    size_t sect_ab_dist = bool(sect_len) + ab_len;
    double sect_ab_ratio = norm_distance(sect_ab_dist, sect_len + sect_ab_len, score_cutoff);

    size_t sect_ba_dist = bool(sect_len) + ba_len;
    double sect_ba_ratio = norm_distance(sect_ba_dist, sect_len + sect_ba_len, score_cutoff);

    return std::max({result, sect_ab_ratio, sect_ba_ratio});
}
} // namespace fuzz_detail

template <typename InputIt1, typename InputIt2>
double token_set_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    return fuzz_detail::token_set_ratio(detail::sorted_split(first1, last1),
                                        detail::sorted_split(first2, last2), score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double token_set_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return token_set_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2), detail::to_end(s2),
                           score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedTokenSetRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                               double) const
{
    if (score_cutoff > 100) return 0;

    return fuzz_detail::token_set_ratio(tokens_s1, detail::sorted_split(first2, last2), score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedTokenSetRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *          partial_token_set_ratio
 *********************************************/

namespace fuzz_detail {
template <typename InputIt1, typename InputIt2>
double partial_token_set_ratio(const rapidfuzz::detail::SplittedSentenceView<InputIt1>& tokens_a,
                               const rapidfuzz::detail::SplittedSentenceView<InputIt2>& tokens_b,
                               const double score_cutoff)
{
    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (tokens_a.empty() || tokens_b.empty()) return 0;

    auto decomposition = detail::set_decomposition(tokens_a, tokens_b);

    // exit early when there is a common word in both sequences
    if (!decomposition.intersection.empty()) return 100;

    return partial_ratio(decomposition.difference_ab.join(), decomposition.difference_ba.join(),
                         score_cutoff);
}
} // namespace fuzz_detail

template <typename InputIt1, typename InputIt2>
double partial_token_set_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                               double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    return fuzz_detail::partial_token_set_ratio(detail::sorted_split(first1, last1),
                                                detail::sorted_split(first2, last2), score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double partial_token_set_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return partial_token_set_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2),
                                   detail::to_end(s2), score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedPartialTokenSetRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                                      double) const
{
    if (score_cutoff > 100) return 0;

    return fuzz_detail::partial_token_set_ratio(tokens_s1, detail::sorted_split(first2, last2), score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedPartialTokenSetRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *                token_ratio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double token_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    auto tokens_a = detail::sorted_split(first1, last1);
    auto tokens_b = detail::sorted_split(first2, last2);

    auto decomposition = detail::set_decomposition(tokens_a, tokens_b);
    auto intersect = decomposition.intersection;
    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    if (!intersect.empty() && (diff_ab.empty() || diff_ba.empty())) return 100;

    auto diff_ab_joined = diff_ab.join();
    auto diff_ba_joined = diff_ba.join();

    size_t ab_len = diff_ab_joined.size();
    size_t ba_len = diff_ba_joined.size();
    size_t sect_len = intersect.length();

    double result = ratio(tokens_a.join(), tokens_b.join(), score_cutoff);

    // string length sect+ab <-> sect and sect+ba <-> sect
    size_t sect_ab_len = sect_len + bool(sect_len) + ab_len;
    size_t sect_ba_len = sect_len + bool(sect_len) + ba_len;

    size_t cutoff_distance = fuzz_detail::score_cutoff_to_distance(score_cutoff, sect_ab_len + sect_ba_len);
    size_t dist = indel_distance(diff_ab_joined, diff_ba_joined, cutoff_distance);
    if (dist <= cutoff_distance)
        result = std::max(result, fuzz_detail::norm_distance(dist, sect_ab_len + sect_ba_len, score_cutoff));

    // exit early since the other ratios are 0
    if (!sect_len) return result;

    // levenshtein distance sect+ab <-> sect and sect+ba <-> sect
    // since only sect is similar in them the distance can be calculated based on
    // the length difference
    size_t sect_ab_dist = bool(sect_len) + ab_len;
    double sect_ab_ratio = fuzz_detail::norm_distance(sect_ab_dist, sect_len + sect_ab_len, score_cutoff);

    size_t sect_ba_dist = bool(sect_len) + ba_len;
    double sect_ba_ratio = fuzz_detail::norm_distance(sect_ba_dist, sect_len + sect_ba_len, score_cutoff);

    return std::max({result, sect_ab_ratio, sect_ba_ratio});
}

template <typename Sentence1, typename Sentence2>
double token_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return token_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2), detail::to_end(s2),
                       score_cutoff);
}

namespace fuzz_detail {
template <typename CharT1, typename CachedCharT1, typename InputIt2>
double token_ratio(const rapidfuzz::detail::SplittedSentenceView<CharT1>& s1_tokens,
                   const CachedRatio<CachedCharT1>& cached_ratio_s1_sorted, InputIt2 first2, InputIt2 last2,
                   double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    auto s2_tokens = detail::sorted_split(first2, last2);

    auto decomposition = detail::set_decomposition(s1_tokens, s2_tokens);
    auto intersect = decomposition.intersection;
    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    if (!intersect.empty() && (diff_ab.empty() || diff_ba.empty())) return 100;

    auto diff_ab_joined = diff_ab.join();
    auto diff_ba_joined = diff_ba.join();

    size_t ab_len = diff_ab_joined.size();
    size_t ba_len = diff_ba_joined.size();
    size_t sect_len = intersect.length();

    double result = cached_ratio_s1_sorted.similarity(s2_tokens.join(), score_cutoff);

    // string length sect+ab <-> sect and sect+ba <-> sect
    size_t sect_ab_len = sect_len + bool(sect_len) + ab_len;
    size_t sect_ba_len = sect_len + bool(sect_len) + ba_len;

    size_t cutoff_distance = score_cutoff_to_distance(score_cutoff, sect_ab_len + sect_ba_len);
    size_t dist = indel_distance(diff_ab_joined, diff_ba_joined, cutoff_distance);
    if (dist <= cutoff_distance)
        result = std::max(result, norm_distance(dist, sect_ab_len + sect_ba_len, score_cutoff));

    // exit early since the other ratios are 0
    if (!sect_len) return result;

    // levenshtein distance sect+ab <-> sect and sect+ba <-> sect
    // since only sect is similar in them the distance can be calculated based on
    // the length difference
    size_t sect_ab_dist = bool(sect_len) + ab_len;
    double sect_ab_ratio = norm_distance(sect_ab_dist, sect_len + sect_ab_len, score_cutoff);

    size_t sect_ba_dist = bool(sect_len) + ba_len;
    double sect_ba_ratio = norm_distance(sect_ba_dist, sect_len + sect_ba_len, score_cutoff);

    return std::max({result, sect_ab_ratio, sect_ba_ratio});
}

// todo this is a temporary solution until WRatio is properly implemented using other scorers
template <typename CharT1, typename InputIt1, typename InputIt2>
double token_ratio(const std::vector<CharT1>& s1_sorted,
                   const rapidfuzz::detail::SplittedSentenceView<InputIt1>& tokens_s1,
                   const detail::BlockPatternMatchVector& blockmap_s1_sorted, InputIt2 first2, InputIt2 last2,
                   double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    auto tokens_b = detail::sorted_split(first2, last2);

    auto decomposition = detail::set_decomposition(tokens_s1, tokens_b);
    auto intersect = decomposition.intersection;
    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    if (!intersect.empty() && (diff_ab.empty() || diff_ba.empty())) return 100;

    auto diff_ab_joined = diff_ab.join();
    auto diff_ba_joined = diff_ba.join();

    size_t ab_len = diff_ab_joined.size();
    size_t ba_len = diff_ba_joined.size();
    size_t sect_len = intersect.length();

    double result = 0;
    auto s2_sorted = tokens_b.join();
    if (s1_sorted.size() < 65) {
        auto r1 = detail::make_range(s1_sorted);
        auto r2 = detail::make_range(s2_sorted);
        size_t lensum = r1.size() + r2.size();
        size_t dist = detail::indel_distance(blockmap_s1_sorted, r1, r2,
                                             detail::cutoff_percent_to_dist(lensum, score_cutoff));
        result = fuzz_detail::norm_distance(dist, lensum, score_cutoff);
    }
    else {
        result = fuzz::ratio(s1_sorted, s2_sorted, score_cutoff);
    }

    // string length sect+ab <-> sect and sect+ba <-> sect
    size_t sect_ab_len = sect_len + bool(sect_len) + ab_len;
    size_t sect_ba_len = sect_len + bool(sect_len) + ba_len;

    size_t cutoff_distance = score_cutoff_to_distance(score_cutoff, sect_ab_len + sect_ba_len);
    size_t dist = indel_distance(diff_ab_joined, diff_ba_joined, cutoff_distance);
    if (dist <= cutoff_distance)
        result = std::max(result, norm_distance(dist, sect_ab_len + sect_ba_len, score_cutoff));

    // exit early since the other ratios are 0
    if (!sect_len) return result;

    // levenshtein distance sect+ab <-> sect and sect+ba <-> sect
    // since only sect is similar in them the distance can be calculated based on
    // the length difference
    size_t sect_ab_dist = bool(sect_len) + ab_len;
    double sect_ab_ratio = norm_distance(sect_ab_dist, sect_len + sect_ab_len, score_cutoff);

    size_t sect_ba_dist = bool(sect_len) + ba_len;
    double sect_ba_ratio = norm_distance(sect_ba_dist, sect_len + sect_ba_len, score_cutoff);

    return std::max({result, sect_ab_ratio, sect_ba_ratio});
}
} // namespace fuzz_detail

template <typename CharT1>
template <typename InputIt2>
double CachedTokenRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                            double) const
{
    return fuzz_detail::token_ratio(s1_tokens, cached_ratio_s1_sorted, first2, last2, score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedTokenRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *            partial_token_ratio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double partial_token_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                           double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    auto tokens_a = detail::sorted_split(first1, last1);
    auto tokens_b = detail::sorted_split(first2, last2);

    auto decomposition = detail::set_decomposition(tokens_a, tokens_b);

    // exit early when there is a common word in both sequences
    if (!decomposition.intersection.empty()) return 100;

    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    double result = partial_ratio(tokens_a.join(), tokens_b.join(), score_cutoff);

    // do not calculate the same partial_ratio twice
    if (tokens_a.word_count() == diff_ab.word_count() && tokens_b.word_count() == diff_ba.word_count()) {
        return result;
    }

    score_cutoff = std::max(score_cutoff, result);
    return std::max(result, partial_ratio(diff_ab.join(), diff_ba.join(), score_cutoff));
}

template <typename Sentence1, typename Sentence2>
double partial_token_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return partial_token_ratio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2),
                               detail::to_end(s2), score_cutoff);
}

namespace fuzz_detail {
template <typename CharT1, typename InputIt1, typename InputIt2>
double partial_token_ratio(const std::vector<CharT1>& s1_sorted,
                           const rapidfuzz::detail::SplittedSentenceView<InputIt1>& tokens_s1,
                           InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    auto tokens_b = detail::sorted_split(first2, last2);

    auto decomposition = detail::set_decomposition(tokens_s1, tokens_b);

    // exit early when there is a common word in both sequences
    if (!decomposition.intersection.empty()) return 100;

    auto diff_ab = decomposition.difference_ab;
    auto diff_ba = decomposition.difference_ba;

    double result = partial_ratio(s1_sorted, tokens_b.join(), score_cutoff);

    // do not calculate the same partial_ratio twice
    if (tokens_s1.word_count() == diff_ab.word_count() && tokens_b.word_count() == diff_ba.word_count()) {
        return result;
    }

    score_cutoff = std::max(score_cutoff, result);
    return std::max(result, partial_ratio(diff_ab.join(), diff_ba.join(), score_cutoff));
}

} // namespace fuzz_detail

template <typename CharT1>
template <typename InputIt2>
double CachedPartialTokenRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff,
                                                   double) const
{
    return fuzz_detail::partial_token_ratio(s1_sorted, tokens_s1, first2, last2, score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedPartialTokenRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *                  WRatio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double WRatio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    if (score_cutoff > 100) return 0;

    constexpr double UNBASE_SCALE = 0.95;

    auto len1 = std::distance(first1, last1);
    auto len2 = std::distance(first2, last2);

    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (!len1 || !len2) return 0;

    double len_ratio = (len1 > len2) ? static_cast<double>(len1) / static_cast<double>(len2)
                                     : static_cast<double>(len2) / static_cast<double>(len1);

    double end_ratio = ratio(first1, last1, first2, last2, score_cutoff);

    const double final_cutoff = score_cutoff;

    if (len_ratio < 1.5) {
        score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), UNBASE_SCALE);
        double r = token_ratio(first1, last1, first2, last2, score_cutoff) * UNBASE_SCALE;
        return std::max(end_ratio, (r >= final_cutoff) ? r : 0.0);
    }

    const double PARTIAL_SCALE = (len_ratio <= 8.0) ? 0.9 : 0.6;

    score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), PARTIAL_SCALE);
    double partial = partial_ratio(first1, last1, first2, last2, score_cutoff) * PARTIAL_SCALE;
    end_ratio = std::max(end_ratio, (partial >= final_cutoff) ? partial : 0.0);

    score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), UNBASE_SCALE);
    double r = partial_token_ratio(first1, last1, first2, last2, score_cutoff) * UNBASE_SCALE * PARTIAL_SCALE;
    return std::max(end_ratio, (r >= final_cutoff) ? r : 0.0);
}

template <typename Sentence1, typename Sentence2>
double WRatio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return WRatio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2), detail::to_end(s2),
                  score_cutoff);
}

template <typename Sentence1>
template <typename InputIt1>
CachedWRatio<Sentence1>::CachedWRatio(InputIt1 first1, InputIt1 last1)
    : s1(first1, last1),
      cached_partial_ratio(first1, last1),
      tokens_s1(detail::sorted_split(s1.data(), s1.data() + s1.size())),
      s1_sorted(tokens_s1.join()),
      blockmap_s1_sorted(detail::make_range(s1_sorted))
{}

template <typename CharT1>
template <typename InputIt2>
double CachedWRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff, double) const
{
    if (score_cutoff > 100) return 0;

    constexpr double UNBASE_SCALE = 0.95;

    size_t len1 = s1.size();
    size_t len2 = static_cast<size_t>(std::distance(first2, last2));

    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (!len1 || !len2) return 0;

    double len_ratio = (len1 > len2) ? static_cast<double>(len1) / static_cast<double>(len2)
                                     : static_cast<double>(len2) / static_cast<double>(len1);

    double end_ratio = cached_partial_ratio.cached_ratio.similarity(first2, last2, score_cutoff);

    const double final_cutoff = score_cutoff;

    if (len_ratio < 1.5) {
        score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), UNBASE_SCALE);
        // use pre calculated values
        double r =
            fuzz_detail::token_ratio(s1_sorted, tokens_s1, blockmap_s1_sorted, first2, last2, score_cutoff) *
            UNBASE_SCALE;
        return std::max(end_ratio, (r >= final_cutoff) ? r : 0.0);
    }

    const double PARTIAL_SCALE = (len_ratio <= 8.0) ? 0.9 : 0.6;

    score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), PARTIAL_SCALE);
    double partial = cached_partial_ratio.similarity(first2, last2, score_cutoff) * PARTIAL_SCALE;
    end_ratio = std::max(end_ratio, (partial >= final_cutoff) ? partial : 0.0);

    score_cutoff = detail::cutoff_unscale(std::max(score_cutoff, end_ratio), UNBASE_SCALE);
    double r = fuzz_detail::partial_token_ratio(s1_sorted, tokens_s1, first2, last2, score_cutoff) *
               UNBASE_SCALE * PARTIAL_SCALE;
    return std::max(end_ratio, (r >= final_cutoff) ? r : 0.0);
}

template <typename CharT1>
template <typename Sentence2>
double CachedWRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

/**********************************************
 *                QRatio
 *********************************************/

template <typename InputIt1, typename InputIt2>
double QRatio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff)
{
    ptrdiff_t len1 = std::distance(first1, last1);
    ptrdiff_t len2 = std::distance(first2, last2);

    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (!len1 || !len2) return 0;

    return ratio(first1, last1, first2, last2, score_cutoff);
}

template <typename Sentence1, typename Sentence2>
double QRatio(const Sentence1& s1, const Sentence2& s2, double score_cutoff)
{
    return QRatio(detail::to_begin(s1), detail::to_end(s1), detail::to_begin(s2), detail::to_end(s2),
                  score_cutoff);
}

template <typename CharT1>
template <typename InputIt2>
double CachedQRatio<CharT1>::similarity(InputIt2 first2, InputIt2 last2, double score_cutoff, double) const
{
    auto len2 = std::distance(first2, last2);

    /* in FuzzyWuzzy this returns 0. For sake of compatibility return 0 here as well
     * see https://github.com/rapidfuzz/RapidFuzz/issues/110 */
    if (s1.empty() || !len2) return 0;

    return cached_ratio.similarity(first2, last2, score_cutoff);
}

template <typename CharT1>
template <typename Sentence2>
double CachedQRatio<CharT1>::similarity(const Sentence2& s2, double score_cutoff, double) const
{
    return similarity(detail::to_begin(s2), detail::to_end(s2), score_cutoff);
}

} // namespace fuzz
} // namespace rapidfuzz
