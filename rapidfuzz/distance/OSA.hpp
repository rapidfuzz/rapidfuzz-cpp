/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#pragma once

#include "rapidfuzz/details/MultiPatternStorage.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/distance/OSA_impl.hpp"
#include <limits>

namespace rapidfuzz {

/** @defgroup OSA OSA */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup OSA
 */
template <typename InputIt1, typename InputIt2>
size_t osa_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                    size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::OSA::distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the optimal string alignment (OSA) distance.
 *
 * @ingroup OSA
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1` is
 * returned instead. Default is the maximum value, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t osa_distance(const Sentence1& s1, const Sentence2& s2,
                    size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::OSA::distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup OSA
 */
template <typename InputIt1, typename InputIt2>
size_t osa_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                      size_t score_cutoff = 0)
{
    return detail::OSA::similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the optimal string alignment (OSA) similarity.
 *
 * @ingroup OSA
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
 * instead. Default is 0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t osa_similarity(const Sentence1& s1, const Sentence2& s2, size_t score_cutoff = 0)
{
    return detail::OSA::similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup OSA
 */
template <typename InputIt1, typename InputIt2>
double osa_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                               double score_cutoff = 1.0)
{
    return detail::OSA::normalized_distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized optimal string alignment (OSA) distance as a double between 0.0
 * (identical) and 1.0 (completely different).
 *
 * @ingroup OSA
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double osa_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    return detail::OSA::normalized_distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup OSA
 */
template <typename InputIt1, typename InputIt2>
double osa_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                 double score_cutoff = 0.0)
{
    return detail::OSA::normalized_similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized optimal string alignment (OSA) similarity as a double between 0.0
 * (completely different) and 1.0 (identical).
 *
 * @ingroup OSA
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double osa_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    return detail::OSA::normalized_similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup OSA
 */
template <typename InputIt1, typename InputIt2>
Editops osa_editops(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                    size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::osa_editops(detail::make_range(first1, last1), detail::make_range(first2, last2),
                               score_hint);
}

/**
 * @brief Calculates the edit operations that turn s1 into s2.
 *
 * @ingroup OSA
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_hint Expected result. Only used to select a faster implementation. The distance stays the
 *   same, but it can change which of several optimal alignments is returned.
 * Default deactivates this behaviour.
 * @return edit operations required to turn s1 into s2
 */
template <typename Sentence1, typename Sentence2>
Editops osa_editops(const Sentence1& s1, const Sentence2& s2,
                    size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::osa_editops(detail::make_range(s1), detail::make_range(s2), score_hint);
}

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiOSAShort : public detail::MultiDistanceBase<MultiOSAShort<MaxLen>, size_t, 0,
                                                        std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiOSAShort<MaxLen>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiOSAShort<MaxLen>, size_t>;

    using VecType = typename detail::MultiShortPatternStorage<MaxLen>::VecType;

public:
    explicit MultiOSAShort(size_t count) : storage(count)
    {
        str_lens.resize(result_count());
        str_masks.resize(result_count());
    }

    MultiOSAShort(const MultiOSAShort&) = default;
    MultiOSAShort(MultiOSAShort&&) = default;
    MultiOSAShort& operator=(const MultiOSAShort& other)
    {
        return *this = MultiOSAShort(other);
    }
    MultiOSAShort& operator=(MultiOSAShort&&) = default;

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
        size_t idx = storage.insert(detail::make_range(first1, last1));
        str_lens[idx] = static_cast<VecType>(len);
        /* mask used when computing D[m,j] in the paper 10^(m-1). Empty strings are not handled by it */
        str_masks[idx] = len ? static_cast<VecType>(UINT64_C(1) << (len - 1)) : static_cast<VecType>(0);
        this->track_len(len);
    }

private:
    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        auto scores_ = detail::MutableRange<size_t>(scores, score_count);
        detail::osa_hyrroe2003_simd<VecType>(scores_, storage.PM, str_lens.data(), str_masks.data(), s2,
                                             score_cutoff);
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return (len1 > len2) ? len1 - len2 : len2 - len1;
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return std::max(len1, len2);
    }

    template <typename InputIt2>
    size_t maximum(size_t s1_idx, const detail::Range<InputIt2>& s2) const
    {
        return length_maximum(str_lens[s1_idx], s2.size());
    }

    size_t get_input_count() const noexcept
    {
        return storage.input_count;
    }

    detail::MultiShortPatternStorage<MaxLen> storage;
    std::vector<VecType> str_lens;
    std::vector<VecType> str_masks;
};

struct MultiOSALong
    : public detail::MultiDistanceBase<MultiOSALong, size_t, 0, std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiOSALong, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiOSALong, size_t>;

public:
    MultiOSALong(size_t count) : storage(count)
    {}

    MultiOSALong(const MultiOSALong&) = default;
    MultiOSALong(MultiOSALong&&) = default;
    MultiOSALong& operator=(const MultiOSALong& other)
    {
        return *this = MultiOSALong(other);
    }
    MultiOSALong& operator=(MultiOSALong&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return detail::MultiLongPatternStorage<>::result_count(count);
    }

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
        storage.insert(detail::make_range(first1, last1));
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
        this->track_len(str_lens.back());
    }

private:
    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        storage.for_each_group(scores, score_count,
                               [&](size_t* group_scores, const detail::BlockPatternMatchVector& PM,
                                   size_t words, const size_t* lens1) {
                                   detail::osa_simd_blockwise(group_scores, PM, words, lens1, s2,
                                                              score_cutoff);
                               });
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return (len1 > len2) ? len1 - len2 : len2 - len1;
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return std::max(len1, len2);
    }

    template <typename InputIt2>
    size_t maximum(size_t s1_idx, const detail::Range<InputIt2>& s2) const
    {
        return length_maximum(str_lens[s1_idx], s2.size());
    }

    size_t get_input_count() const noexcept
    {
        return str_lens.size();
    }

    std::vector<size_t> str_lens;
    detail::MultiLongPatternStorage<> storage;
};
} /* namespace experimental */
#endif

/**
 * @brief Cached version of the optimal string alignment (OSA) scorer: stores the preprocessed first sequence,
 * so it can be compared with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup OSA
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedOSA
    : public detail::CachedDistanceBase<CachedOSA<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedOSA(InputIt1 first1, InputIt1 last1) : s1(first1, last1), PM(detail::make_range(first1, last1))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     */
    template <typename Sentence1>
    explicit CachedOSA(const Sentence1& s1_) : CachedOSA(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedOSA(const CachedOSA&) = default;
    CachedOSA(CachedOSA&&) = default;
    CachedOSA& operator=(const CachedOSA& other)
    {
        return *this = CachedOSA(other);
    }
    CachedOSA& operator=(CachedOSA&&) = default;

private:
    friend detail::CachedDistanceBase<CachedOSA<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedOSA<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return std::max(s1.size(), s2.size());
    }

    template <typename InputIt2>
    size_t _distance(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t) const
    {
        size_t res;
        if (s1.empty())
            res = s2.size();
        else if (s2.empty())
            res = s1.size();
        else if (s1.size() < 64)
            res = detail::osa_hyrroe2003<false>(PM, s1.size(), s2, score_cutoff).dist;
        else
            res = detail::osa_hyrroe2003_block<false, false>(PM, s1.size(), s2, score_cutoff).dist;

        return (res <= score_cutoff) ? res : score_cutoff + 1;
    }

    std::vector<CharT1> s1;
    detail::BlockPatternMatchVector PM;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
CachedOSA(const Sentence1& s1_) -> CachedOSA<char_type<Sentence1>>;

template <typename InputIt1>
CachedOSA(InputIt1 first1, InputIt1 last1) -> CachedOSA<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
