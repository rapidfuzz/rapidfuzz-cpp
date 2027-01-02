/* SPDX-License-Identifier: MIT */
/* Copyright © 2022-present Max Bachmann */

#pragma once

#include "rapidfuzz/distance/Indel_impl.hpp"
#include "rapidfuzz/distance/LCSseq.hpp"
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace rapidfuzz {

/** @defgroup Indel Indel */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Indel
 */
template <typename InputIt1, typename InputIt2>
size_t indel_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                      size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::Indel::distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Indel distance.
 *
 * @ingroup Indel
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1` is
 * returned instead. Default is the maximum value, which deactivates this behaviour.
 * @return distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t indel_distance(const Sentence1& s1, const Sentence2& s2,
                      size_t score_cutoff = std::numeric_limits<size_t>::max())
{
    return detail::Indel::distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Indel
 */
template <typename InputIt1, typename InputIt2>
size_t indel_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                        size_t score_cutoff = 0.0)
{
    return detail::Indel::similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the Indel similarity.
 *
 * @ingroup Indel
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
 * instead. Default is 0, which deactivates this behaviour.
 * @return similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
size_t indel_similarity(const Sentence1& s1, const Sentence2& s2, size_t score_cutoff = 0.0)
{
    return detail::Indel::similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Indel
 */
template <typename InputIt1, typename InputIt2>
double indel_normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                 double score_cutoff = 1.0)
{
    return detail::Indel::normalized_distance(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized Indel distance as a double between 0.0 (identical) and 1.0 (completely
 * different).
 *
 * @ingroup Indel
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
 * returned instead. Default is 1.0, which deactivates this behaviour.
 * @return normalized distance between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double indel_normalized_distance(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 1.0)
{
    return detail::Indel::normalized_distance(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Indel
 */
template <typename InputIt1, typename InputIt2>
double indel_normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                   double score_cutoff = 0.0)
{
    return detail::Indel::normalized_similarity(first1, last1, first2, last2, score_cutoff, score_cutoff);
}

/**
 * @brief Calculates the normalized Indel similarity as a double between 0.0 (completely different) and 1.0
 * (identical).
 *
 * @ingroup Indel
 * @tparam Sentence1 sequence type with begin() and end()
 * @tparam Sentence2 sequence type with begin() and end()
 * @param s1 first sequence
 * @param s2 second sequence
 * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0 is
 * returned instead. Default is 0.0, which deactivates this behaviour.
 * @return normalized similarity between s1 and s2
 */
template <typename Sentence1, typename Sentence2>
double indel_normalized_similarity(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0.0)
{
    return detail::Indel::normalized_similarity(s1, s2, score_cutoff, score_cutoff);
}

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Indel
 */
template <typename InputIt1, typename InputIt2>
Editops indel_editops(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                      size_t score_hint = std::numeric_limits<size_t>::max())
{
    return lcs_seq_editops(first1, last1, first2, last2, score_hint);
}

/**
 * @brief Calculates the edit operations that turn s1 into s2.
 *
 * @ingroup Indel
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
Editops indel_editops(const Sentence1& s1, const Sentence2& s2,
                      size_t score_hint = std::numeric_limits<size_t>::max())
{
    return lcs_seq_editops(s1, s2, score_hint);
}

#ifdef RAPIDFUZZ_SIMD
namespace fuzz {
namespace experimental {
template <int MaxLen>
struct MultiRatioShort;
struct MultiRatioLong;
} /* namespace experimental */
} /* namespace fuzz */

namespace experimental {
template <int MaxLen>
struct MultiIndelShort : public detail::MultiDistanceBase<MultiIndelShort<MaxLen>, size_t, 0,
                                                          std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiIndelShort<MaxLen>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiIndelShort<MaxLen>, size_t>;
    friend struct fuzz::experimental::MultiRatioShort<MaxLen>;

public:
    explicit MultiIndelShort(size_t count) : scorer(count)
    {}

    MultiIndelShort(const MultiIndelShort&) = default;
    MultiIndelShort(MultiIndelShort&&) = default;
    MultiIndelShort& operator=(const MultiIndelShort& other)
    {
        return *this = MultiIndelShort(other);
    }
    MultiIndelShort& operator=(MultiIndelShort&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiLCSseqShort<MaxLen>::result_count(count);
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
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
        this->track_len(str_lens.back());
    }

private:
    static size_t length_best_score(size_t len1, size_t len2)
    {
        return (len1 > len2) ? len1 - len2 : len2 - len1;
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return len1 + len2;
    }

    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        scorer._similarity(scores, score_count, s2);

        for (size_t i = 0; i < get_input_count(); ++i) {
            size_t maximum_ = maximum(i, s2);
            size_t dist = maximum_ - 2 * scores[i];
            scores[i] = (dist <= score_cutoff) ? dist : score_cutoff + 1;
        }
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
    MultiLCSseqShort<MaxLen> scorer;
};

struct MultiIndelLong
    : public detail::MultiDistanceBase<MultiIndelLong, size_t, 0, std::numeric_limits<int64_t>::max()> {
private:
    friend detail::MultiDistanceBase<MultiIndelLong, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiIndelLong, size_t>;
    friend struct fuzz::experimental::MultiRatioLong;

    using Storage = detail::MultiLongPatternStorage<detail::lcs_simd_block_bits, detail::lcs_simd_group_size>;

public:
    explicit MultiIndelLong(size_t count) : storage(count)
    {}

    MultiIndelLong(const MultiIndelLong&) = default;
    MultiIndelLong(MultiIndelLong&&) = default;
    MultiIndelLong& operator=(const MultiIndelLong& other)
    {
        return *this = MultiIndelLong(other);
    }
    MultiIndelLong& operator=(MultiIndelLong&&) = default;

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
    static size_t length_best_score(size_t len1, size_t len2)
    {
        return (len1 > len2) ? len1 - len2 : len2 - len1;
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return len1 + len2;
    }

    template <typename InputIt2>
    void _distance(size_t* scores, size_t score_count, const detail::Range<InputIt2>& s2,
                   size_t score_cutoff = std::numeric_limits<size_t>::max()) const
    {
        static constexpr size_t lanes = Storage::get_lanes();
        storage.for_each_group(
            scores, score_count,
            [&](size_t* group_scores, const Storage::PatternMatchVectors& PM, size_t words,
                const size_t* lens1) {
                /* smallest similarity with maximum - 2 * sim <= score_cutoff */
                size_t cutoffs[lanes];
                for (size_t j = 0; j < lanes; ++j) {
                    size_t maximum_ = length_maximum(lens1[j], s2.size());
                    cutoffs[j] = (maximum_ > score_cutoff) ? detail::ceil_div(maximum_ - score_cutoff, 2) : 0;
                }

                detail::lcs_simd_blockwise(group_scores, PM, words, lens1, s2, cutoffs);

                for (size_t j = 0; j < lanes; ++j) {
                    size_t dist = length_maximum(lens1[j], s2.size()) - 2 * group_scores[j];
                    group_scores[j] = (dist <= score_cutoff) ? dist : score_cutoff + 1;
                }
            });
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
struct MultiIndelSmallBand : public detail::MultiDistanceBase<MultiIndelSmallBand<MaxCutoff>, size_t, 0,
                                                              std::numeric_limits<int64_t>::max()> {
    static_assert(MaxCutoff == 3 || MaxCutoff == 7 || MaxCutoff == 15, "MaxCutoff has to be 3, 7 or 15");

private:
    friend detail::MultiDistanceBase<MultiIndelSmallBand<MaxCutoff>, size_t, 0,
                                     std::numeric_limits<int64_t>::max()>;
    friend detail::MultiNormalizedMetricBase<MultiIndelSmallBand<MaxCutoff>, size_t>;

    using Lane =
        typename std::conditional<MaxCutoff == 3, uint8_t,
                                  typename std::conditional<MaxCutoff == 7, uint16_t, uint32_t>::type>::type;
    using Storage = detail::MultiSmallBandStorage<Lane>;

public:
    MultiIndelSmallBand(size_t count, size_t longest_len) : storage(count, longest_len)
    {}

    MultiIndelSmallBand(const MultiIndelSmallBand&) = default;
    MultiIndelSmallBand(MultiIndelSmallBand&&) = default;
    MultiIndelSmallBand& operator=(const MultiIndelSmallBand& other)
    {
        return *this = MultiIndelSmallBand(other);
    }
    MultiIndelSmallBand& operator=(MultiIndelSmallBand&&) = default;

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
            throw std::logic_error("MultiIndelSmallBand requires all announced strings to be inserted");

        if (score_cutoff > static_cast<size_t>(MaxCutoff))
            throw std::invalid_argument("score_cutoff has to be <= MaxCutoff for MultiIndelSmallBand");

        storage.for_each_batch(scores, [&](size_t* batch_scores, const detail::SmallBandBatch<Lane>& batch) {
            detail::lcs_simd_narrow_band<true>(batch_scores, batch, s2, score_cutoff);
        });
    }

    static size_t length_best_score(size_t len1, size_t len2)
    {
        return detail::abs_diff(len1, len2);
    }

    static size_t length_maximum(size_t len1, size_t len2)
    {
        return len1 + len2;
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
 * @brief Cached version of the Indel scorer: stores the preprocessed first sequence, so it can be compared
 * with many sequences faster.
 *
 * Calling the member functions does not modify the object, so an instance can be shared between threads.
 *
 * @ingroup Indel
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedIndel
    : public detail::CachedDistanceBase<CachedIndel<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()> {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedIndel(InputIt1 first1, InputIt1 last1)
        : s1_len(static_cast<size_t>(std::distance(first1, last1))), scorer(first1, last1)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to the member functions
     */
    template <typename Sentence1>
    explicit CachedIndel(const Sentence1& s1_) : CachedIndel(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedIndel(const CachedIndel&) = default;
    CachedIndel(CachedIndel&&) = default;
    CachedIndel& operator=(const CachedIndel& other)
    {
        return *this = CachedIndel(other);
    }
    CachedIndel& operator=(CachedIndel&&) = default;

private:
    friend detail::PatternMatchAccess;
    friend detail::CachedDistanceBase<CachedIndel<CharT1>, size_t, 0, std::numeric_limits<int64_t>::max()>;
    friend detail::CachedNormalizedMetricBase<CachedIndel<CharT1>>;

    template <typename InputIt2>
    size_t maximum(const detail::Range<InputIt2>& s2) const
    {
        return s1_len + s2.size();
    }

    template <typename InputIt2>
    size_t _distance(const detail::Range<InputIt2>& s2, size_t score_cutoff, size_t score_hint) const
    {
        size_t maximum_ = maximum(s2);
        size_t lcs_cutoff = detail::cutoff_indel_dist_to_lcs_sim(maximum_, score_cutoff);
        size_t lcs_cutoff_hint = detail::cutoff_indel_dist_to_lcs_sim(maximum_, score_hint);
        size_t lcs_sim = scorer.similarity(s2, lcs_cutoff, lcs_cutoff_hint);
        size_t dist = maximum_ - 2 * lcs_sim;
        return (dist <= score_cutoff) ? dist : score_cutoff + 1;
    }

    size_t s1_len;
    CachedLCSseq<CharT1> scorer;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedIndel(const Sentence1& s1_) -> CachedIndel<char_type<Sentence1>>;

template <typename InputIt1>
CachedIndel(InputIt1 first1, InputIt1 last1) -> CachedIndel<iter_value_t<InputIt1>>;
#endif

} // namespace rapidfuzz
