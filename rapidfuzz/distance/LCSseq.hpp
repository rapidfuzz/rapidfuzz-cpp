/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once
#include "rapidfuzz/details/MultiPatternStorage.hpp"
#include "rapidfuzz/details/MultiSmallBandStorage.hpp"
#include "rapidfuzz/distance/LCSseq_impl.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace rapidfuzz {

namespace detail {
struct PatternMatchAccess;
}

/** @defgroup LCSseq LCSseq */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup LCSseq
 */
template <typename InputIt1, typename InputIt2>
size_t lcs_seq_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                        size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::LCSseq::distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the longest common subsequence distance.
 *
 * @ingroup LCSseq
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1` is
 * returned instead. Default is the maximum value, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t lcs_seq_distance(const Sentence1& s1, const Sentence2& s2,
                        size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::LCSseq::distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup LCSseq
 */
template <typename InputIt1, typename InputIt2>
size_t lcs_seq_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                          size_t score_cutoff = 0)
{
    return detail::LCSseq::similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the longest common subsequence similarity.
 *
 * @ingroup LCSseq
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
 * instead. Default is 0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t lcs_seq_similarity(const Sentence1& s1, const Sentence2& s2, size_t score_cutoff = 0)
{
    return detail::LCSseq::similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup LCSseq
 */
template <typename InputIt1, typename InputIt2>
double lcs_seq_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                   double score_cutoff = 1.0)
{
    return detail::LCSseq::normalized_distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized longest common subsequence distance as a double between 0.0 (identical)
 * and 1.0 (completely different).
 *
 * @ingroup LCSseq
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double lcs_seq_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    return detail::LCSseq::normalized_distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup LCSseq
 */
template <typename InputIt1, typename InputIt2>
double lcs_seq_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                     double score_cutoff = 0.0)
{
    return detail::LCSseq::normalized_similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized longest common subsequence similarity as a double between 0.0 (completely
 * different) and 1.0 (identical).
 *
 * @ingroup LCSseq
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double lcs_seq_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    return detail::LCSseq::normalized_similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup LCSseq
 */
template <typename InputIt1, typename InputIt2>
Editops lcs_seq_editops(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                        size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::lcs_seq_editops(detail::make_range(first1, last1), detail::make_range(first2, last2),
                                   score_hint);
}

/**
 * @brief Calculates the edit operations that turn s1 into s2.
 *
 * @ingroup LCSseq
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
Editops lcs_seq_editops(const Sentence1& s1, const Sentence2& s2,
                        size_t score_hint = std::numeric_limits<size_t>::max())
{
    return detail::lcs_seq_editops(detail::make_range(s1), detail::make_range(s2), score_hint);
}

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiLCSseqShort : public detail::MultiSimilarityBase<MultiLCSseqShort<MaxLen>, size_t, 0,
                                                             std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiSimilarityBase<MultiLCSseqShort<MaxLen>, size_t, 0,
                                       std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLCSseqShort<MaxLen>, size_t>;
    /* calls _similarity, after checking the length skip itself */
    template <int>
    friend struct MultiIndelShort;

    using VecType = typename detail::MultiShortPatternStorage<MaxLen>::VecType;

public:
    explicit MultiLCSseqShort(size_t count) : storage(count)
    {
        str_lens.resize(result_count());
    }

    MultiLCSseqShort(const MultiLCSseqShort&) = default;
    MultiLCSseqShort(MultiLCSseqShort&&) = default;
    MultiLCSseqShort& operator=(const MultiLCSseqShort& other)
    {
        return *this = MultiLCSseqShort(other);
    }
    MultiLCSseqShort& operator=(MultiLCSseqShort&&) = default;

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
        str_lens[storage.insert(detail::make_range(first1, last1))] = len;
        this->track_len(len);
    }

private:
    template <typename InputIt2>
    void _similarity(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                     size_t score_cutoff = 0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        auto scores_ = detail::MutableRange<size_t>(scores, score_count);
        detail::lcs_simd<VecType>(scores_, storage.PM, s2, score_cutoff);
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return std::min(len1, len2);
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
    std::vector<size_t> str_lens;
};

struct MultiLCSseqLong
    : public detail::MultiSimilarityBase<MultiLCSseqLong, size_t, 0, std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiSimilarityBase<MultiLCSseqLong, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLCSseqLong, size_t>;

    using Storage = detail::MultiLongPatternStorage<detail::lcs_simd_block_bits, detail::lcs_simd_group_size>;

public:
    explicit MultiLCSseqLong(size_t count) : storage(count)
    {}

    MultiLCSseqLong(const MultiLCSseqLong&) = default;
    MultiLCSseqLong(MultiLCSseqLong&&) = default;
    MultiLCSseqLong& operator=(const MultiLCSseqLong& other)
    {
        return *this = MultiLCSseqLong(other);
    }
    MultiLCSseqLong& operator=(MultiLCSseqLong&&) = default;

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
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
        this->track_len(str_lens.back());
    }

private:
    template <typename InputIt2>
    void _similarity(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                     size_t score_cutoff = 0) const
    {
        size_t cutoffs[Storage::get_lanes()];
        std::fill(std::begin(cutoffs), std::end(cutoffs), score_cutoff);

        storage.for_each_group(scores, score_count,
                               [&](size_t* group_scores, const Storage::PatternMatchVectors& PM, size_t words,
                                   const size_t* lens1) {
                                   detail::lcs_simd_blockwise(group_scores, PM, words, lens1, s2, cutoffs);
                               });
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return std::min(len1, len2);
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
    Storage storage;
};

template <int MaxCutoff>
struct MultiLCSseqSmallBand : public detail::MultiDistanceBase<MultiLCSseqSmallBand<MaxCutoff>, size_t, 0,
                                                               std::numeric_limits<int64_t>::max()> {
    static_assert(MaxCutoff == 3 || MaxCutoff == 7 || MaxCutoff == 15, "MaxCutoff has to be 3, 7 or 15");

private:
    friend detail::MultiDistanceBase<MultiLCSseqSmallBand<MaxCutoff>, size_t, 0,
                                     std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiLCSseqSmallBand<MaxCutoff>, size_t>;

    using Lane =
        typename std::conditional<MaxCutoff == 3, uint8_t,
                                  typename std::conditional<MaxCutoff == 7, uint16_t, uint32_t>::type>::type;
    using Storage = detail::MultiSmallBandStorage<Lane>;

public:
    MultiLCSseqSmallBand(size_t count, size_t longest_len) : storage(count, longest_len)
    {}

    MultiLCSseqSmallBand(const MultiLCSseqSmallBand&) = default;
    MultiLCSseqSmallBand(MultiLCSseqSmallBand&&) = default;
    MultiLCSseqSmallBand& operator=(const MultiLCSseqSmallBand& other)
    {
        return *this = MultiLCSseqSmallBand(other);
    }
    MultiLCSseqSmallBand& operator=(MultiLCSseqSmallBand&&) = default;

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
            throw std::logic_error("MultiLCSseqSmallBand requires all announced strings to be inserted");

        if (score_cutoff > static_cast<size_t>(MaxCutoff))
            throw std::invalid_argument("score_cutoff has to be <= MaxCutoff for MultiLCSseqSmallBand");

        storage.for_each_batch(scores, [&](size_t* batch_scores, const detail::SmallBandBatch<Lane>& batch) {
            detail::lcs_simd_narrow_band<false>(batch_scores, batch, s2, score_cutoff);
        });
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return detail::abs_diff(len1, len2);
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return std::max(len1, len2);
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
};
} /* namespace experimental */
#endif

/**
 * @brief Cached version of the longest common subsequence scorer: stores the preprocessed first sequence, so
 * it can be compared with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup LCSseq
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedLCSseq
    : detail::CachedSimilarityBase<CachedLCSseq<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedLCSseq(InputIt1 first1, InputIt1 last1) : s1(first1, last1), PM(detail::make_range(first1, last1))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     */
    template <typename Sentence1>
    explicit CachedLCSseq(const Sentence1& s1_) : CachedLCSseq(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedLCSseq(const CachedLCSseq&) = default;
    CachedLCSseq(CachedLCSseq&&) = default;
    CachedLCSseq& operator=(const CachedLCSseq& other)
    {
        return *this = CachedLCSseq(other);
    }
    CachedLCSseq& operator=(CachedLCSseq&&) = default;

private:
    friend detail::PatternMatchAccess;
    friend detail::CachedSimilarityBase<CachedLCSseq<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedLCSseq<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return std::max(s1.size(), s2.size());
    }

    template <typename InputIt2>
    size_t _similarity(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t) const
    {
        return detail::lcs_seq_similarity(PM, detail::make_range(s1), s2, score_cutoff);
    }

    std::vector<CharT1> s1;
    detail::BlockPatternMatchVector PM;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedLCSseq(const Sentence1& s1_) -> CachedLCSseq<char_type<Sentence1>>;

template <typename InputIt1>
CachedLCSseq(InputIt1 first1, InputIt1 last1) -> CachedLCSseq<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
