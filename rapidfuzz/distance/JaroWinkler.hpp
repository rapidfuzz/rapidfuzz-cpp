/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once

#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/distance/JaroWinkler_impl.hpp"

namespace rapidfuzz {

/** @defgroup JaroWinkler JaroWinkler */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup JaroWinkler
 */
template <typename InputIt1, typename InputIt2,
          typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
double jaro_winkler_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                             double prefix_weight = 0.1, double score_cutoff = 1.0)
{
    return detail::JaroWinkler::distance(first1, last1, first2, last2, prefix_weight, score_cutoff,
                                         score_cutoff);
}

/**
 * @brief Calculates the Jaro-Winkler distance.
 *
 * @ingroup JaroWinkler
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param prefix_weight Weight of the common prefix. Has to be between 0 and 1. Default is 0.1.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_winkler_distance(const Sentence1& s1, const Sentence2& s2, double prefix_weight = 0.1,
                             double score_cutoff = 1.0)
{
    return detail::JaroWinkler::distance(s1, s2, prefix_weight, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup JaroWinkler
 */
template <typename InputIt1, typename InputIt2,
          typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
double jaro_winkler_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                               double prefix_weight = 0.1, double score_cutoff = 0.0)
{
    return detail::JaroWinkler::similarity(first1, last1, first2, last2, prefix_weight, score_cutoff,
                                           score_cutoff);
}

/**
 * @brief Calculates the Jaro-Winkler similarity.
 *
 * @ingroup JaroWinkler
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param prefix_weight Weight of the common prefix. Has to be between 0 and 1. Default is 0.1.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_winkler_similarity(const Sentence1& s1, const Sentence2& s2, double prefix_weight = 0.1,
                               double score_cutoff = 0.0)
{
    return detail::JaroWinkler::similarity(s1, s2, prefix_weight, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup JaroWinkler
 */
template <typename InputIt1, typename InputIt2,
          typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
double jaro_winkler_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                        double prefix_weight = 0.1, double score_cutoff = 1.0)
{
    return detail::JaroWinkler::normalized_distance(first1, last1, first2, last2, prefix_weight, score_cutoff,
                                                    score_cutoff);
}

/**
 * @brief Calculates the normalized Jaro-Winkler distance as a double between 0.0 (identical) and 1.0
 * (completely different).
 *
 * @ingroup JaroWinkler
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param prefix_weight Weight of the common prefix. Has to be between 0 and 1. Default is 0.1.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_winkler_normalized_distance(const Sentence1& s1, const Sentence2& s2, double prefix_weight = 0.1,
                                        double score_cutoff = 1.0)
{
    return detail::JaroWinkler::normalized_distance(s1, s2, prefix_weight, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup JaroWinkler
 */
template <typename InputIt1, typename InputIt2,
          typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
double jaro_winkler_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                          double prefix_weight = 0.1, double score_cutoff = 0.0)
{
    return detail::JaroWinkler::normalized_similarity(first1, last1, first2, last2, prefix_weight,
                                                      score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized Jaro-Winkler similarity as a double between 0.0 (completely different)
 * and 1.0 (identical).
 *
 * @ingroup JaroWinkler
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param prefix_weight Weight of the common prefix. Has to be between 0 and 1. Default is 0.1.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_winkler_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                          double prefix_weight = 0.1, double score_cutoff = 0.0)
{
    return detail::JaroWinkler::normalized_similarity(s1, s2, prefix_weight, score_cutoff, score_cutoff);
}

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiJaroWinklerShort
    : public detail::MultiSimilarityBase<MultiJaroWinklerShort<MaxLen>, double, 0, 1> {

private:
    friend detail::MultiSimilarityBase<MultiJaroWinklerShort<MaxLen>, double, 0, 1>;
    friend detail::MultiNormalizedMetricBase<MultiJaroWinklerShort<MaxLen>, double>;

public:
    explicit MultiJaroWinklerShort(size_t count, double prefix_weight_ = 0.1)
        : scorer(count), prefix_weight(prefix_weight_)
    {}

    MultiJaroWinklerShort(const MultiJaroWinklerShort&) = default;
    MultiJaroWinklerShort(MultiJaroWinklerShort&&) = default;
    MultiJaroWinklerShort& operator=(const MultiJaroWinklerShort& other)
    {
        return *this = MultiJaroWinklerShort(other);
    }
    MultiJaroWinklerShort& operator=(MultiJaroWinklerShort&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiJaroShort<MaxLen>::result_count(count);
    }

    /**
     * @brief get minimum size required for result vectors passed into
     * - distance
     * - similarity
     * - normalized_distance
     * - normalized_similarity
     *
     * @return minimum vector size
     */
    size_t result_count() const
    {
        return scorer.result_count();
    }

    template <typename Sentence1>
    void insert(const Sentence1& s1_)
    {
        insert(detail::to_begin(s1_), detail::to_end(s1_));
    }

    template <typename InputIt1>
    void insert(InputIt1 first1, InputIt1 last1)
    {
        scorer.insert(first1, last1);
        size_t len = static_cast<size_t>(std::distance(first1, last1));
        std::array<uint64_t, 4> prefix;
        auto s1 = detail::make_range(first1, last1);
        for (size_t i = 0; i < std::min(len, size_t(4)); ++i)
            prefix[i] = static_cast<uint64_t>(s1[i]);

        str_lens.push_back(len);
        prefixes.push_back(prefix);
        this->track_len(len);
    }

private:
    template <typename InputIt2>
    void _similarity(double* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                     double score_cutoff = 0.0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        scorer._similarity(scores, score_count, s2, std::min(0.7, score_cutoff));

        for (size_t i = 0; i < get_input_count(); ++i) {
            if (scores[i] > 0.7) {
                size_t min_length = std::min(s2.size(), str_lens[i]);
                size_t max_prefix = std::min(min_length, size_t(4));
                size_t prefix = 0;
                for (; prefix < max_prefix; ++prefix)
                    if (static_cast<uint64_t>(s2[prefix]) != prefixes[i][prefix]) break;

                scores[i] = detail::jaro_winkler_add_prefix(scores[i], prefix, prefix_weight);
            }

            if (scores[i] < score_cutoff) scores[i] = 0.0;
        }
    }

    double length_best_score(size_t len1, size_t len2) const
    {
        double sim = MultiJaroShort<MaxLen>::length_best_score(len1, len2);
        size_t prefix = std::min(std::min(len1, len2), size_t(4));
        return std::nextafter(detail::jaro_winkler_add_prefix(sim, prefix, prefix_weight), 2.0);
    }

    static double length_maximum(size_t, size_t)
    {
        return 1.0;
    }

    template <typename InputIt2>
    double maximum(size_t, const detail::Range<InputIt2>&) const
    {
        return 1.0;
    }

    size_t get_input_count() const noexcept
    {
        return str_lens.size();
    }

    std::vector<size_t> str_lens;
    // todo this could lead to incorrect results when comparing uint64_t with int64_t
    std::vector<std::array<uint64_t, 4>> prefixes;
    MultiJaroShort<MaxLen> scorer;
    double prefix_weight;
};

} /* namespace experimental */
#endif /* RAPIDFUZZ_SIMD */

/**
 * @brief Cached version of the Jaro-Winkler scorer: stores the preprocessed first sequence, so it can be
 * compared with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup JaroWinkler
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedJaroWinkler : public detail::CachedSimilarityBase<CachedJaroWinkler<CharT1>, double, 0, 1> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedJaroWinkler(InputIt1 first1, InputIt1 last1, double _prefix_weight = 0.1)
        : prefix_weight(_prefix_weight), s1(first1, last1), PM(detail::make_range(first1, last1))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     * @param _prefix_weight Weight of the common prefix. Has to be between 0 and 1. Default is 0.1.
     */
    template <typename Sentence1>
    explicit CachedJaroWinkler(const Sentence1& s1_, double _prefix_weight = 0.1)
        : CachedJaroWinkler(detail::to_begin(s1_), detail::to_end(s1_), _prefix_weight)
    {}

    CachedJaroWinkler(const CachedJaroWinkler&) = default;
    CachedJaroWinkler(CachedJaroWinkler&&) = default;
    CachedJaroWinkler& operator=(const CachedJaroWinkler& other)
    {
        return *this = CachedJaroWinkler(other);
    }
    CachedJaroWinkler& operator=(CachedJaroWinkler&&) = default;

private:
    friend detail::CachedSimilarityBase<CachedJaroWinkler<CharT1>, double, 0, 1>;
    friend detail::CachedNormalizedMetricBase<CachedJaroWinkler<CharT1>>;

    template <typename InputIt2>
    double maximum(const detail::Range<InputIt2>&) const
    {
        return 1.0;
    }

    template <typename InputIt2>
    double _similarity(const detail::Range<InputIt2>& s2, double score_cutoff, double) const
    {
        return detail::jaro_winkler_similarity(PM, detail::make_range(s1), s2, prefix_weight, score_cutoff);
    }

    double prefix_weight;
    std::vector<CharT1> s1;
    detail::BlockPatternMatchVector PM;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedJaroWinkler(const Sentence1& s1_, double _prefix_weight = 0.1)
    -> CachedJaroWinkler<char_type<Sentence1>>;

template <typename InputIt1>
CachedJaroWinkler(InputIt1 first1, InputIt1 last1, double _prefix_weight = 0.1)
    -> CachedJaroWinkler<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
