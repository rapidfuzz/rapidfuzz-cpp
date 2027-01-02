/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/MultiPatternStorage.hpp"
#include "rapidfuzz/details/MultiSmallBandStorage.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/distance/Levenshtein_impl.hpp"
#include <limits>
#include <memory>
#include <stdexcept>

namespace rapidfuzz {

/** @defgroup Levenshtein Levenshtein */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Levenshtein
 */
template <typename InputIt1, typename InputIt2>
size_t levenshtein_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                            LevenshteinWeightTable weights = {1, 1, 1},
                            size_t score_cutoff = std::numeric_limits<size_t>::max(),
                            size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::Levenshtein::distance(first1, last1, first2, last2, weights, score_cutoff, score_hint);
}

/**
 * @brief Calculates the Levenshtein distance.
 *
 * @ingroup Levenshtein
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param weights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1, 1,
 * 1}.
 * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1` is
 * returned instead. Default is the maximum value, which deactivates this behaviour.
 * @param score_hint Expected result. Only used to select a faster implementation, never changes the result.
 * Default deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t levenshtein_distance(const Sentence1& s1, const Sentence2& s2,
                            LevenshteinWeightTable weights = {1, 1, 1},
                            size_t score_cutoff = std::numeric_limits<size_t>::max(),
                            size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::Levenshtein::distance(s1, s2, weights, score_cutoff, score_hint);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Levenshtein
 */
template <typename InputIt1, typename InputIt2>
size_t levenshtein_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                              LevenshteinWeightTable weights = {1, 1, 1}, size_t score_cutoff = 0,
                              size_t score_hint = 0)
{
    return detail::Levenshtein::similarity(first1, last1, first2, last2, weights, score_cutoff, score_hint);
}

/**
 * @brief Calculates the Levenshtein similarity.
 *
 * @ingroup Levenshtein
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param weights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1, 1,
 * 1}.
 * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
 * instead. Default is 0, which deactivates this behaviour.
 * @param score_hint Expected result. Only used to select a faster implementation, never changes the result.
 * Default deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t levenshtein_similarity(const Sentence1& s1, const Sentence2& s2,
                              LevenshteinWeightTable weights = {1, 1, 1}, size_t score_cutoff = 0,
                              size_t score_hint = 0)
{
    return detail::Levenshtein::similarity(s1, s2, weights, score_cutoff, score_hint);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Levenshtein
 */
template <typename InputIt1, typename InputIt2>
double levenshtein_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                       LevenshteinWeightTable weights = {1, 1, 1}, double score_cutoff = 1.0,
                                       double score_hint = 1.0)
{
    return detail::Levenshtein::normalized_distance(first1, last1, first2, last2, weights, score_cutoff,
                                                    score_hint);
}

/**
 * @brief Calculates the normalized Levenshtein distance as a double between 0.0 (identical) and 1.0
 * (completely different).
 *
 * @ingroup Levenshtein
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param weights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1, 1,
 * 1}.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @param score_hint Expected result. Only used to select a faster implementation, never changes the result.
 * Default deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double levenshtein_normalized_distance(const Sentence1& s1, const Sentence2& s2,
                                       LevenshteinWeightTable weights = {1, 1, 1}, double score_cutoff = 1.0,
                                       double score_hint = 1.0)
{
    return detail::Levenshtein::normalized_distance(s1, s2, weights, score_cutoff, score_hint);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Levenshtein
 */
template <typename InputIt1, typename InputIt2>
double levenshtein_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                         LevenshteinWeightTable weights = {1, 1, 1},
                                         double score_cutoff = 0.0, double score_hint = 0.0)
{
    return detail::Levenshtein::normalized_similarity(first1, last1, first2, last2, weights, score_cutoff,
                                                      score_hint);
}

/**
 * @brief Calculates the normalized Levenshtein similarity as a double between 0.0 (completely different)
 * and 1.0 (identical).
 *
 * @ingroup Levenshtein
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param weights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1, 1,
 * 1}.
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @param score_hint Expected result. Only used to select a faster implementation, never changes the result.
 * Default deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double levenshtein_normalized_similarity(const Sentence1& s1, const Sentence2& s2,
                                         LevenshteinWeightTable weights = {1, 1, 1},
                                         double score_cutoff = 0.0, double score_hint = 0.0)
{
    return detail::Levenshtein::normalized_similarity(s1, s2, weights, score_cutoff, score_hint);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Levenshtein
 */
template <typename InputIt1, typename InputIt2>
Editops levenshtein_editops(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                            LevenshteinWeightTable weights = {1, 1, 1},
                            size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::levenshtein_editops(detail::make_range(first1, last1), detail::make_range(first2, last2),
                                       weights, score_hint);
}

/**
 * @brief Calculates the edit operations that turn s1 into s2.
 *
 * @ingroup Levenshtein
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param weights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1, 1,
 * 1}. The number of operations is only the distance for the default weights, otherwise the distance is
 * the sum of the weights of the operations. Weights that are neither uniform nor make replacements
 * pointless (replace_cost >= insert_cost + delete_cost) use a quadratic time and memory implementation.
 * @param score_hint Expected result. Only used to select a faster implementation. The distance stays the
 *   same, but it can change which of several optimal alignments is returned.
 * Default deactivates this behaviour.
 * @return edit operations required to turn s1 into s2
 */
template <typename Sentence1, typename Sentence2>
Editops levenshtein_editops(const Sentence1& s1, const Sentence2& s2,
                            LevenshteinWeightTable weights = {1, 1, 1},
                            size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::levenshtein_editops(detail::make_range(s1), detail::make_range(s2), weights, score_hint);
}

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiLevenshteinShort : public detail::MultiDistanceBase<MultiLevenshteinShort<MaxLen>, size_t, 0,
                                                                std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiLevenshteinShort<MaxLen>, size_t, 0,
                                     std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLevenshteinShort<MaxLen>, size_t>;

    using VecType = typename detail::MultiShortPatternStorage<MaxLen>::VecType;

public:
    explicit MultiLevenshteinShort(size_t count, LevenshteinWeightTable aWeights = {1, 1, 1})
        : storage(count), weights(aWeights)
    {
        str_lens.resize(result_count());
        str_masks.resize(result_count());
        bool uniform =
            weights.insert_cost == weights.delete_cost && weights.insert_cost == weights.replace_cost;
        bool no_replace = weights.replace_cost >= weights.insert_cost + weights.delete_cost;
        if (!uniform && !no_replace) throw std::invalid_argument("unsupported weights");
    }

    MultiLevenshteinShort(const MultiLevenshteinShort&) = default;
    MultiLevenshteinShort(MultiLevenshteinShort&&) = default;
    MultiLevenshteinShort& operator=(const MultiLevenshteinShort& other)
    {
        return *this = MultiLevenshteinShort(other);
    }
    MultiLevenshteinShort& operator=(MultiLevenshteinShort&&) = default;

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

        detail::levenshtein_check_weights(MaxLen, s2.size(), weights);

        auto scores_ = detail::MutableRange<size_t>(scores, result_count());

        /* no substitutions are performed -> only the LCS is relevant */
        if (weights.replace_cost >= weights.insert_cost + weights.delete_cost) {
            detail::lcs_simd<VecType>(scores_, storage.PM, s2, 0);

            for (size_t i = 0; i < result_count(); ++i)
                scores[i] = detail::levenshtein_no_replace_dist(static_cast<size_t>(str_lens[i]), s2.size(),
                                                                scores[i], weights, score_cutoff);
            return;
        }

        /* uniform Levenshtein multiplied with the common factor */
        if (weights.insert_cost == 0) {
            for (size_t i = 0; i < result_count(); ++i)
                scores[i] = 0;
            return;
        }

        size_t new_score_cutoff = detail::ceil_div(score_cutoff, weights.insert_cost);
        detail::levenshtein_hyrroe2003_simd<VecType>(scores_, storage.PM, str_lens.data(), str_masks.data(),
                                                     s2, new_score_cutoff);

        if (weights.insert_cost != 1) {
            for (size_t i = 0; i < result_count(); ++i) {
                size_t dist = scores[i] * weights.insert_cost;
                scores[i] = (dist <= score_cutoff) ? dist : score_cutoff + 1;
            }
        }
    }

    size_t length_best_score(size_t len1, size_t len2) const
    {
        return (len1 > len2) ? (len1 - len2) * weights.delete_cost : (len2 - len1) * weights.insert_cost;
    }

    size_t length_maximum(size_t len1, size_t len2) const
    {
        return detail::levenshtein_maximum(len1, len2, weights);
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
    LevenshteinWeightTable weights;
};

struct MultiLevenshteinLong
    : public detail::MultiDistanceBase<MultiLevenshteinLong, size_t, 0, std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiLevenshteinLong, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLevenshteinLong, size_t>;

public:
    MultiLevenshteinLong(size_t count, LevenshteinWeightTable aWeights = {1, 1, 1})
        : scorer(count), weights(aWeights)
    {
        bool uniform =
            weights.insert_cost == weights.delete_cost && weights.insert_cost == weights.replace_cost;
        if (!uniform) throw std::invalid_argument("unsupported weights");
    }

    MultiLevenshteinLong(const MultiLevenshteinLong&) = default;
    MultiLevenshteinLong(MultiLevenshteinLong&&) = default;
    MultiLevenshteinLong& operator=(const MultiLevenshteinLong& other)
    {
        return *this = MultiLevenshteinLong(other);
    }
    MultiLevenshteinLong& operator=(MultiLevenshteinLong&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return detail::MultiLongPatternStorage<>::result_count(count);
    }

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
        scorer.insert(detail::make_range(first1, last1));
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
        this->track_len(str_lens.back());
    }

private:
    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        detail::levenshtein_check_weights(this->max_len, s2.size(), weights);

        if (weights.insert_cost == 0) {
            std::fill(scores, scores + get_input_count(), 0);
            return;
        }

        size_t new_score_cutoff = detail::ceil_div(score_cutoff, weights.insert_cost);
        scorer.for_each_group(scores, score_count,
                              [&](size_t* group_scores, const detail::BlockPatternMatchVector& PM,
                                  size_t words, const size_t* lens1) {
                                  detail::levenshtein_simd_blockwise(group_scores, PM, words, lens1, s2,
                                                                     new_score_cutoff);
                              });

        if (weights.insert_cost != 1) {
            for (size_t i = 0; i < get_input_count(); ++i) {
                size_t dist = scores[i] * weights.insert_cost;
                scores[i] = (dist <= score_cutoff) ? dist : score_cutoff + 1;
            }
        }
    }

    size_t length_best_score(size_t len1, size_t len2) const
    {
        return (len1 > len2) ? (len1 - len2) * weights.delete_cost : (len2 - len1) * weights.insert_cost;
    }

    size_t length_maximum(size_t len1, size_t len2) const
    {
        return detail::levenshtein_maximum(len1, len2, weights);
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
    detail::MultiLongPatternStorage<> scorer;
    LevenshteinWeightTable weights;
};

template <int MaxCutoff>
struct MultiLevenshteinSmallBand
    : public detail::MultiDistanceBase<MultiLevenshteinSmallBand<MaxCutoff>, size_t, 0,
                                       std::numeric_limits<int64_t>::max()> {
    static_assert(MaxCutoff == 3 || MaxCutoff == 7 || MaxCutoff == 15, "MaxCutoff has to be 3, 7 or 15");

private:
    friend detail::MultiDistanceBase<MultiLevenshteinSmallBand<MaxCutoff>, size_t, 0,
                                     std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLevenshteinSmallBand<MaxCutoff>, size_t>;

    using Lane =
        typename std::conditional<MaxCutoff == 3, uint8_t,
                                  typename std::conditional<MaxCutoff == 7, uint16_t, uint32_t>::type>::type;
    using Storage = detail::MultiSmallBandStorage<Lane>;

public:
    MultiLevenshteinSmallBand(size_t count, size_t longest_len, LevenshteinWeightTable aWeights = {1, 1, 1})
        : storage(count, longest_len), weights(aWeights)
    {
        bool uniform =
            weights.insert_cost == weights.delete_cost && weights.insert_cost == weights.replace_cost;
        if (!uniform) throw std::invalid_argument("unsupported weights");
    }

    MultiLevenshteinSmallBand(const MultiLevenshteinSmallBand&) = default;
    MultiLevenshteinSmallBand(MultiLevenshteinSmallBand&&) = default;
    MultiLevenshteinSmallBand& operator=(const MultiLevenshteinSmallBand& other)
    {
        return *this = MultiLevenshteinSmallBand(other);
    }
    MultiLevenshteinSmallBand& operator=(MultiLevenshteinSmallBand&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return Storage::result_count(count);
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
        this->track_len(static_cast<size_t>(std::distance(first1, last1)));
    }

private:
    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        if (storage.pos != storage.input_count)
            throw std::logic_error("MultiLevenshteinSmallBand requires all announced strings to be inserted");

        detail::levenshtein_check_weights(storage.longest_len, s2.size(), weights);

        if (weights.insert_cost == 0) {
            std::fill(scores, scores + get_input_count(), 0);
            return;
        }

        const size_t max = detail::ceil_div(score_cutoff, weights.insert_cost);
        if (max > static_cast<size_t>(MaxCutoff))
            throw std::invalid_argument(
                "score_cutoff has to be <= MaxCutoff * insert_cost for MultiLevenshteinSmallBand");

        storage.for_each_batch(scores, [&](size_t* batch_scores, const detail::SmallBandBatch<Lane>& batch) {
            detail::levenshtein_simd_narrow_band<Lane>(batch_scores, batch, s2, max);
            if (batch.has_short) detail::levenshtein_simd_narrow_short<Lane>(batch_scores, batch, s2, max);
        });

        if (weights.insert_cost != 1) {
            for (size_t i = 0; i < get_input_count(); ++i) {
                size_t dist = scores[i] * weights.insert_cost;
                scores[i] = (dist <= score_cutoff) ? dist : score_cutoff + 1;
            }
        }
    }

    size_t length_best_score(size_t len1, size_t len2) const
    {
        return (len1 > len2) ? (len1 - len2) * weights.delete_cost : (len2 - len1) * weights.insert_cost;
    }

    size_t length_maximum(size_t len1, size_t len2) const
    {
        return detail::levenshtein_maximum(len1, len2, weights);
    }

    template <typename InputIt2>
    size_t maximum(size_t s1_idx, const detail::Range<InputIt2>& s2) const
    {
        return length_maximum(storage.str_lens[s1_idx], s2.size());
    }

    size_t get_input_count() const noexcept
    {
        return storage.input_count;
    }

    Storage storage;
    LevenshteinWeightTable weights;
};
} /* namespace experimental */
#endif /* RAPIDFUZZ_SIMD */

/**
 * @brief Cached version of the Levenshtein scorer: stores the preprocessed first sequence, so it can be
 * compared with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup Levenshtein
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedLevenshtein : public detail::CachedDistanceBase<CachedLevenshtein<CharT1>, size_t, 0,
                                                             std::numeric_limits<int64_t>::max()> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedLevenshtein(InputIt1 first1, InputIt1 last1, LevenshteinWeightTable aWeights = {1, 1, 1})
        : s1(first1, last1), PM(detail::make_range(first1, last1)), weights(aWeights)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     * @param aWeights Operation costs in the form `{insert_cost, delete_cost, replace_cost}`. Default is {1,
     * 1, 1}.
     */
    template <typename Sentence1>
    explicit CachedLevenshtein(const Sentence1& s1_, LevenshteinWeightTable aWeights = {1, 1, 1})
        : CachedLevenshtein(detail::to_begin(s1_), detail::to_end(s1_), aWeights)
    {}

    CachedLevenshtein(const CachedLevenshtein&) = default;
    CachedLevenshtein(CachedLevenshtein&&) = default;
    CachedLevenshtein& operator=(const CachedLevenshtein& other)
    {
        return *this = CachedLevenshtein(other);
    }
    CachedLevenshtein& operator=(CachedLevenshtein&&) = default;

private:
    friend detail::CachedDistanceBase<CachedLevenshtein<CharT1>, size_t, 0,
                                      std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedLevenshtein<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return detail::levenshtein_maximum(s1.size(), s2.size(), weights);
    }

    template <typename InputIt2>
    size_t _distance(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t score_hint) const
    {
        detail::levenshtein_check_weights(s1.size(), s2.size(), weights);

        if (weights.insert_cost == weights.delete_cost) {
            /* when insertions + deletions operations are free there can not be any edit distance */
            if (weights.insert_cost == 0) return 0;

            /* uniform Levenshtein multiplied with the common factor */
            if (weights.insert_cost == weights.replace_cost) {
                // max can make use of the common divisor of the three weights
                size_t new_score_cutoff = detail::ceil_div(score_cutoff, weights.insert_cost);
                size_t new_score_hint = detail::ceil_div(score_hint, weights.insert_cost);
                size_t dist = detail::uniform_levenshtein_distance(PM, detail::make_range(s1), s2,
                                                                   new_score_cutoff, new_score_hint);
                dist *= weights.insert_cost;

                return (dist <= score_cutoff) ? dist : score_cutoff + 1;
            }
        }

        /* no substitutions are performed -> only the LCS is relevant */
        if (weights.replace_cost >= weights.insert_cost + weights.delete_cost) {
            size_t lcs_cutoff =
                detail::levenshtein_no_replace_lcs_cutoff(s1.size(), s2.size(), weights, score_cutoff);
            size_t lcs_sim = detail::lcs_seq_similarity(PM, detail::make_range(s1), s2, lcs_cutoff);
            return detail::levenshtein_no_replace_dist(s1.size(), s2.size(), lcs_sim, weights, score_cutoff);
        }

        return detail::generalized_levenshtein_distance(detail::make_range(s1), s2, weights, score_cutoff);
    }

    std::vector<CharT1> s1;
    detail::BlockPatternMatchVector PM;
    LevenshteinWeightTable weights;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedLevenshtein(const Sentence1& s1_, LevenshteinWeightTable aWeights = {1, 1, 1})
    -> CachedLevenshtein<char_type<Sentence1>>;

template <typename InputIt1>
CachedLevenshtein(InputIt1 first1, InputIt1 last1, LevenshteinWeightTable aWeights = {1, 1, 1})
    -> CachedLevenshtein<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
