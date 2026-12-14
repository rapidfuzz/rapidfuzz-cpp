/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#pragma once
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/distance/Hamming_impl.hpp"
#include <limits>

namespace rapidfuzz {

/** @defgroup Hamming Hamming */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Hamming
 */
template <typename InputIt1, typename InputIt2>
size_t hamming_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, bool pad_ = true,
                        size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::Hamming::distance(first1, last1, first2, last2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Hamming distance.
 *
 * @ingroup Hamming
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
 * sequences of different length throw `std::invalid_argument`. Default is true.
 * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1` is
 * returned instead. Default is the maximum value, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t hamming_distance(const Sentence1& s1, const Sentence2& s2, bool pad_ = true,
                        size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::Hamming::distance(s1, s2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Hamming
 */
template <typename InputIt1, typename InputIt2>
size_t hamming_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, bool pad_ = true,
                          size_t score_cutoff = 0)
{
    return detail::Hamming::similarity(first1, last1, first2, last2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Hamming similarity.
 *
 * @ingroup Hamming
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
 * sequences of different length throw `std::invalid_argument`. Default is true.
 * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
 * instead. Default is 0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t hamming_similarity(const Sentence1& s1, const Sentence2& s2, bool pad_ = true, size_t score_cutoff = 0)
{
    return detail::Hamming::similarity(s1, s2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Hamming
 */
template <typename InputIt1, typename InputIt2>
double hamming_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                   bool pad_ = true, double score_cutoff = 1.0)
{
    return detail::Hamming::normalized_distance(first1, last1, first2, last2, pad_, score_cutoff,
                                                score_cutoff);
}

/**
 * @brief Calculates the normalized Hamming distance as a double between 0.0 (identical) and 1.0 (completely
 * different).
 *
 * @ingroup Hamming
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
 * sequences of different length throw `std::invalid_argument`. Default is true.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double hamming_normalized_distance(const Sentence1& s1, const Sentence2& s2, bool pad_ = true,
                                   double score_cutoff = 1.0)
{
    return detail::Hamming::normalized_distance(s1, s2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Hamming
 */
template <typename InputIt1, typename InputIt2>
Editops hamming_editops(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, bool pad_ = true,
                        size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::hamming_editops(detail::make_range(first1, last1), detail::make_range(first2, last2), pad_,
                                   score_hint);
}

/**
 * @brief Calculates the edit operations that turn s1 into s2.
 *
 * @ingroup Hamming
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
 * sequences of different length throw `std::invalid_argument`. Default is true.
 * @param score_hint Expected result. Only used to select a faster implementation, never changes the result.
 * Default deactivates this behaviour.
 * @return edit operations required to turn s1 into s2
 */
template <typename Sentence1, typename Sentence2>
Editops hamming_editops(const Sentence1& s1, const Sentence2& s2, bool pad_ = true,
                        size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::hamming_editops(detail::make_range(s1), detail::make_range(s2), pad_, score_hint);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Hamming
 */
template <typename InputIt1, typename InputIt2>
double hamming_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                     bool pad_ = true, double score_cutoff = 0.0)
{
    return detail::Hamming::normalized_similarity(first1, last1, first2, last2, pad_, score_cutoff,
                                                  score_cutoff);
}

/**
 * @brief Calculates the normalized Hamming similarity as a double between 0.0 (completely different) and 1.0
 * (identical).
 *
 * @ingroup Hamming
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
 * sequences of different length throw `std::invalid_argument`. Default is true.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double hamming_normalized_similarity(const Sentence1& s1, const Sentence2& s2, bool pad_ = true,
                                     double score_cutoff = 0.0)
{
    return detail::Hamming::normalized_similarity(s1, s2, pad_, score_cutoff, score_cutoff);
}

/**
 * @brief Cached version of the Hamming scorer: stores the preprocessed first sequence, so it can be compared
 * with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup Hamming
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedHamming : public detail::CachedDistanceBase<CachedHamming<CharT1>, size_t, 0,
                                                         std::numeric_limits<int64_t>::max()> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedHamming(InputIt1 first1, InputIt1 last1, bool pad_ = true) : s1(first1, last1), pad(pad_)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     * @param pad_ If true the remaining characters of the longer sequence count as mismatches. If false,
     * sequences of different length throw `std::invalid_argument`. Default is true.
     */
    template <typename Sentence1>
    explicit CachedHamming(const Sentence1& s1_, bool pad_ = true)
        : CachedHamming(detail::to_begin(s1_), detail::to_end(s1_), pad_)
    {}

private:
    friend detail::CachedDistanceBase<CachedHamming<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedHamming<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return detail::hamming_maximum(s1.size(), s2.size(), pad);
    }

    template <typename InputIt2>
    size_t _distance(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t score_hint) const
    {
        return detail::Hamming::distance(s1, s2, pad, score_cutoff, score_hint);
    }

    std::vector<CharT1> s1;
    bool pad;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedHamming(const Sentence1& s1_, bool pad_ = true) -> CachedHamming<char_type<Sentence1>>;

template <typename InputIt1>
CachedHamming(InputIt1 first1, InputIt1 last1, bool pad_ = true) -> CachedHamming<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
