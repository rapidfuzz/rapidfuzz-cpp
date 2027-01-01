/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once

#include "rapidfuzz/details/MultiPatternStorage.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/distance/Jaro_impl.hpp"
#include <stdlib.h>

namespace rapidfuzz {

/** @defgroup Jaro Jaro */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Jaro
 */
template <typename InputIt1, typename InputIt2>
double jaro_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                     double score_cutoff = 1.0)
{
    return detail::Jaro::distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Jaro distance.
 *
 * @ingroup Jaro
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    return detail::Jaro::distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Jaro
 */
template <typename InputIt1, typename InputIt2>
double jaro_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                       double score_cutoff = 0.0)
{
    return detail::Jaro::similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Jaro similarity.
 *
 * @ingroup Jaro
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    return detail::Jaro::similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Jaro
 */
template <typename InputIt1, typename InputIt2>
double jaro_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                double score_cutoff = 1.0)
{
    return detail::Jaro::normalized_distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized Jaro distance as a double between 0.0 (identical) and 1.0 (completely
 * different).
 *
 * @ingroup Jaro
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    return detail::Jaro::normalized_distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Jaro
 */
template <typename InputIt1, typename InputIt2>
double jaro_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                  double score_cutoff = 0.0)
{
    return detail::Jaro::normalized_similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized Jaro similarity as a double between 0.0 (completely different) and 1.0
 * (identical).
 *
 * @ingroup Jaro
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double jaro_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    return detail::Jaro::normalized_similarity(s1, s2, score_cutoff, score_cutoff);
}

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiJaroShort : public detail::MultiSimilarityBase<MultiJaroShort<MaxLen>, double, 0, 1> {

private:
    friend detail::MultiSimilarityBase<MultiJaroShort<MaxLen>, double, 0, 1>;
    friend detail::MultiNormalizedMetricBase<MultiJaroShort<MaxLen>, double>;
    /* calls _similarity, after checking the length skip itself */
    template <int>
    friend struct MultiJaroWinklerShort;

    using VecType = typename detail::MultiShortPatternStorage<MaxLen>::VecType;

public:
    explicit MultiJaroShort(size_t count) : storage(count), str_lens(storage.result_count(), VecType(0))
    {}

    MultiJaroShort(const MultiJaroShort&) = default;
    MultiJaroShort(MultiJaroShort&&) = default;
    MultiJaroShort& operator=(const MultiJaroShort& other)
    {
        return *this = MultiJaroShort(other);
    }
    MultiJaroShort& operator=(MultiJaroShort&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return detail::MultiShortPatternStorage<MaxLen>::result_count(count);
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
        return storage.result_count();
    }

    template <typename Sentence1>
    void insert(const Sentence1& s1_)
    {
        insert(detail::to_begin(s1_), detail::to_end(s1_));
    }

    template <typename InputIt1>
    void insert(InputIt1 first1, InputIt1 last1)
    {
        size_t len = static_cast<size_t>(std::distance(first1, last1));
        str_lens[storage.insert(detail::make_range(first1, last1))] = static_cast<VecType>(len);
        this->track_len(len);
    }

private:
    template <typename InputIt2>
    void _similarity(double* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                     double score_cutoff = 0.0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        auto scores_ = detail::MutableRange<double>(scores, score_count);
        detail::jaro_similarity_simd<VecType>(scores_, storage.PM, str_lens.data(), str_lens.size(), s2,
                                              score_cutoff);
    }

    static double length_best_score(size_t len1, size_t len2)
    {
        if (!len2) return len1 ? 0.0 : 1.0;
        if (!len1) return 0.0;
        return detail::jaro_calculate_similarity(len1, len2, std::min(len1, len2), 0);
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
        return storage.input_count;
    }

    detail::MultiShortPatternStorage<MaxLen> storage;
    std::vector<VecType> str_lens;
};

} /* namespace experimental */
#endif /* RAPIDFUZZ_SIMD */

/**
 * @brief Cached version of the Jaro scorer: stores the preprocessed first sequence, so it can be compared
 * with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup Jaro
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedJaro : public detail::CachedSimilarityBase<CachedJaro<CharT1>, double, 0, 1> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedJaro(InputIt1 first1, InputIt1 last1) : s1(first1, last1), PM(detail::make_range(first1, last1))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     */
    template <typename Sentence1>
    explicit CachedJaro(const Sentence1& s1_) : CachedJaro(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedJaro(const CachedJaro&) = default;
    CachedJaro(CachedJaro&&) = default;
    CachedJaro& operator=(const CachedJaro& other)
    {
        return *this = CachedJaro(other);
    }
    CachedJaro& operator=(CachedJaro&&) = default;

private:
    friend detail::CachedSimilarityBase<CachedJaro<CharT1>, double, 0, 1>;
    friend detail::CachedNormalizedMetricBase<CachedJaro<CharT1>>;

    template <typename InputIt2>
    double maximum(const detail::Range<InputIt2>&) const
    {
        return 1.0;
    }

    template <typename InputIt2>
    double _similarity(const detail::Range<InputIt2>& s2, double score_cutoff, double) const
    {
        return detail::jaro_similarity(PM, detail::make_range(s1), s2, score_cutoff);
    }

    std::vector<CharT1> s1;
    detail::BlockPatternMatchVector PM;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedJaro(const Sentence1& s1_) -> CachedJaro<char_type<Sentence1>>;

template <typename InputIt1>
CachedJaro(InputIt1 first1, InputIt1 last1) -> CachedJaro<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
