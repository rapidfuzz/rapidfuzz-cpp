/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#pragma once
#include "rapidfuzz/details/PatternMatchVector.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/distance/Indel.hpp"

namespace rapidfuzz {
namespace fuzz {

namespace fuzz_detail {
static RAPIDFUZZ_CONSTEXPR_CXX14 double norm_distance(size_t dist, size_t lensum, double score_cutoff = 0)
{
    double score =
        (lensum > 0) ? 100.0 * static_cast<double>(lensum - dist) / static_cast<double>(lensum) : 100.0;

    return (score >= score_cutoff) ? score : 0;
}
} /* namespace fuzz_detail */

/**
 * @defgroup Fuzz Fuzz
 * A collection of string matching algorithms from FuzzyWuzzy
 * @{
 */

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff = 0);

/**
 * @brief calculates a simple ratio between two strings
 *
 * @details
 * @code{.cpp}
 * // score is 96.55
 * double score = ratio("this is a test", "this is a test!")
 * @endcode
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiRatioShort {
public:
    explicit MultiRatioShort(size_t count) : scorer(count)
    {}

    MultiRatioShort(const MultiRatioShort&) = default;
    MultiRatioShort(MultiRatioShort&&) = default;
    MultiRatioShort& operator=(const MultiRatioShort& other)
    {
        return *this = MultiRatioShort(other);
    }
    MultiRatioShort& operator=(MultiRatioShort&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return rapidfuzz::experimental::MultiIndelShort<MaxLen>::result_count(count);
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
        scorer.insert(first1, last1);
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        similarity(scores, score_count, detail::make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        std::vector<size_t> dists(result_count());
        size_t len2 = static_cast<size_t>(std::distance(detail::to_begin(s2), detail::to_end(s2)));
        scorer.distance(dists.data(), dists.size(), s2,
                        detail::cutoff_percent_to_dist(scorer.max_len + len2, score_cutoff));

        for (size_t i = 0; i < scorer.get_input_count(); ++i)
            scores[i] = fuzz_detail::norm_distance(dists[i], scorer.str_lens[i] + len2, score_cutoff);
    }

private:
    rapidfuzz::experimental::MultiIndelShort<MaxLen> scorer;
};

struct MultiRatioLong {
public:
    explicit MultiRatioLong(size_t count) : scorer(count)
    {}

    MultiRatioLong(const MultiRatioLong&) = default;
    MultiRatioLong(MultiRatioLong&&) = default;
    MultiRatioLong& operator=(const MultiRatioLong& other)
    {
        return *this = MultiRatioLong(other);
    }
    MultiRatioLong& operator=(MultiRatioLong&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return rapidfuzz::experimental::MultiIndelLong::result_count(count);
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
        scorer.insert(first1, last1);
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        similarity(scores, score_count, detail::make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        std::vector<size_t> dists(result_count());
        size_t len2 = static_cast<size_t>(std::distance(detail::to_begin(s2), detail::to_end(s2)));
        scorer.distance(dists.data(), dists.size(), s2,
                        detail::cutoff_percent_to_dist(scorer.max_len + len2, score_cutoff));

        for (size_t i = 0; i < scorer.get_input_count(); ++i)
            scores[i] = fuzz_detail::norm_distance(dists[i], scorer.str_lens[i] + len2, score_cutoff);
    }

private:
    rapidfuzz::experimental::MultiIndelLong scorer;
};
} /* namespace experimental */
#endif

/**
 * @brief Cached version of fuzz::ratio: stores the preprocessed first sequence, so it can be compared with
 * many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedRatio(InputIt1 first1, InputIt1 last1)
        : s1_len(static_cast<size_t>(std::distance(first1, last1))), cached_indel(first1, last1)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1 sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedRatio(const Sentence1& s1) : CachedRatio(detail::to_begin(s1), detail::to_end(s1))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    // private:
    size_t s1_len;
    CachedIndel<CharT1> cached_indel;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
CachedRatio(const Sentence1& s1) -> CachedRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedRatio(InputIt1 first1, InputIt1 last1) -> CachedRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
ScoreAlignment<double> partial_ratio_alignment(InputIt1 first1, InputIt1 last1, InputIt2 first2,
                                               InputIt2 last2, double score_cutoff = 0);

/**
 * @brief calculates the fuzz::partial_ratio and the position of the best alignment
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2
 * @param s2 string to compare with s1
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return the ratio as `score` and the aligned part of s1 (`src_start`, `src_end`)
 * and of s2 (`dest_start`, `dest_end`), or 0 as score when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
ScoreAlignment<double> partial_ratio_alignment(const Sentence1& s1, const Sentence2& s2,
                                               double score_cutoff = 0);

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double partial_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                     double score_cutoff = 0);

/**
 * @brief calculates the fuzz::ratio of the optimal string alignment
 *
 * @details
 * @code{.cpp}
 * // score is 100
 * double score = partial_ratio("this is a test", "this is a test!")
 * @endcode
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double partial_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::partial_ratio: stores the preprocessed first sequence, so it can be compared
 * with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedPartialRatio {
    template <typename>
    friend struct CachedWRatio;

    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedPartialRatio(InputIt1 first1, InputIt1 last1);

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedPartialRatio(const Sentence1& s1_)
        : CachedPartialRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedPartialRatio(const CachedPartialRatio&) = default;
    CachedPartialRatio(CachedPartialRatio&&) = default;
    CachedPartialRatio& operator=(const CachedPartialRatio& other)
    {
        return *this = CachedPartialRatio(other);
    }
    CachedPartialRatio& operator=(CachedPartialRatio&&) = default;

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

private:
    std::vector<CharT1> s1;
    CachedRatio<CharT1> cached_ratio;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedPartialRatio(const Sentence1& s1) -> CachedPartialRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedPartialRatio(InputIt1 first1, InputIt1 last1) -> CachedPartialRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double token_sort_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                        double score_cutoff = 0);

/**
 * @brief Sorts the words in the strings and calculates the fuzz::ratio between
 * them
 *
 * @details
 * @code{.cpp}
 * // score is 100
 * double score = token_sort_ratio("fuzzy wuzzy was a bear", "wuzzy fuzzy was a
 * bear")
 * @endcode
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double token_sort_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiTokenSortRatioShort {
public:
    explicit MultiTokenSortRatioShort(size_t count) : scorer(count)
    {}

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiRatioShort<MaxLen>::result_count(count);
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
        scorer.insert(detail::sorted_split(first1, last1).join());
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        scorer.similarity(scores, score_count, detail::sorted_split(first2, last2).join(), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        similarity(scores, score_count, detail::to_begin(s2), detail::to_end(s2), score_cutoff);
    }

private:
    MultiRatioShort<MaxLen> scorer;
};

struct MultiTokenSortRatioLong {
public:
    explicit MultiTokenSortRatioLong(size_t count) : scorer(count)
    {}

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiRatioLong::result_count(count);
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
        scorer.insert(detail::sorted_split(first1, last1).join());
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        scorer.similarity(scores, score_count, detail::sorted_split(first2, last2).join(), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        similarity(scores, score_count, detail::to_begin(s2), detail::to_end(s2), score_cutoff);
    }

private:
    MultiRatioLong scorer;
};
} /* namespace experimental */
#endif

// todo CachedRatio speed for equal strings vs original implementation
/**
 * @brief Cached version of fuzz::token_sort_ratio: stores the preprocessed first sequence, so it can be
 * compared with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedTokenSortRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedTokenSortRatio(InputIt1 first1, InputIt1 last1)
        : s1_sorted(detail::sorted_split(first1, last1).join()), cached_ratio(s1_sorted)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1 sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedTokenSortRatio(const Sentence1& s1)
        : CachedTokenSortRatio(detail::to_begin(s1), detail::to_end(s1))
    {}

    CachedTokenSortRatio(const CachedTokenSortRatio&) = default;
    CachedTokenSortRatio(CachedTokenSortRatio&&) = default;
    CachedTokenSortRatio& operator=(const CachedTokenSortRatio& other)
    {
        return *this = CachedTokenSortRatio(other);
    }
    CachedTokenSortRatio& operator=(CachedTokenSortRatio&&) = default;

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

private:
    std::vector<detail::normalized_char_t<CharT1>> s1_sorted;
    CachedRatio<detail::normalized_char_t<CharT1>> cached_ratio;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedTokenSortRatio(const Sentence1& s1) -> CachedTokenSortRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedTokenSortRatio(InputIt1 first1, InputIt1 last1) -> CachedTokenSortRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double partial_token_sort_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                double score_cutoff = 0);

/**
 * @brief Sorts the words in the strings and calculates the fuzz::partial_ratio
 * between them
 *
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double partial_token_sort_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::partial_token_sort_ratio: stores the preprocessed first sequence, so it can
 * be compared with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedPartialTokenSortRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedPartialTokenSortRatio(InputIt1 first1, InputIt1 last1)
        : s1_sorted(detail::sorted_split(first1, last1).join()), cached_partial_ratio(s1_sorted)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1 sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedPartialTokenSortRatio(const Sentence1& s1)
        : CachedPartialTokenSortRatio(detail::to_begin(s1), detail::to_end(s1))
    {}

    CachedPartialTokenSortRatio(const CachedPartialTokenSortRatio&) = default;
    CachedPartialTokenSortRatio(CachedPartialTokenSortRatio&&) = default;
    CachedPartialTokenSortRatio& operator=(const CachedPartialTokenSortRatio& other)
    {
        return *this = CachedPartialTokenSortRatio(other);
    }
    CachedPartialTokenSortRatio& operator=(CachedPartialTokenSortRatio&&) = default;

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

private:
    std::vector<detail::normalized_char_t<CharT1>> s1_sorted;
    CachedPartialRatio<detail::normalized_char_t<CharT1>> cached_partial_ratio;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedPartialTokenSortRatio(const Sentence1& s1)
    -> CachedPartialTokenSortRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedPartialTokenSortRatio(InputIt1 first1, InputIt1 last1)
    -> CachedPartialTokenSortRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double token_set_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                       double score_cutoff = 0);

/**
 * @brief Compares the words in the strings based on unique and common words
 * between them using fuzz::ratio
 *
 * @details
 * @code{.cpp}
 * // score1 is 83.87
 * double score1 = token_sort_ratio("fuzzy was a bear", "fuzzy fuzzy was a
 * bear")
 * // score2 is 100
 * double score2 = token_set_ratio("fuzzy was a bear", "fuzzy fuzzy was a bear")
 * @endcode
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double token_set_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::token_set_ratio: stores the preprocessed first sequence, so it can be
 * compared with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedTokenSetRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedTokenSetRatio(InputIt1 first1, InputIt1 last1)
        : s1(first1, last1), tokens_s1(detail::sorted_split(s1.data(), s1.data() + s1.size()))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedTokenSetRatio(const Sentence1& s1_)
        : CachedTokenSetRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    CachedTokenSetRatio(const CachedTokenSetRatio& other)
        : s1(other.s1), tokens_s1(detail::rebase_tokens(other.tokens_s1, other.s1.data(), s1.data()))
    {}
    CachedTokenSetRatio(CachedTokenSetRatio&&) = default;
    CachedTokenSetRatio& operator=(const CachedTokenSetRatio& other)
    {
        if (this != &other) *this = CachedTokenSetRatio(other);
        return *this;
    }
    CachedTokenSetRatio& operator=(CachedTokenSetRatio&&) = default;

private:
    std::vector<CharT1> s1;
    detail::SplittedSentenceView<detail::range_iterator_t<const CharT1*>> tokens_s1;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedTokenSetRatio(const Sentence1& s1) -> CachedTokenSetRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedTokenSetRatio(InputIt1 first1, InputIt1 last1) -> CachedTokenSetRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double partial_token_set_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                               double score_cutoff = 0);

/**
 * @brief Compares the words in the strings based on unique and common words
 * between them using fuzz::partial_ratio
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double partial_token_set_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::partial_token_set_ratio: stores the preprocessed first sequence, so it can
 * be compared with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedPartialTokenSetRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedPartialTokenSetRatio(InputIt1 first1, InputIt1 last1)
        : s1(first1, last1), tokens_s1(detail::sorted_split(s1.data(), s1.data() + s1.size()))
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedPartialTokenSetRatio(const Sentence1& s1_)
        : CachedPartialTokenSetRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    CachedPartialTokenSetRatio(const CachedPartialTokenSetRatio& other)
        : s1(other.s1), tokens_s1(detail::rebase_tokens(other.tokens_s1, other.s1.data(), s1.data()))
    {}
    CachedPartialTokenSetRatio(CachedPartialTokenSetRatio&&) = default;
    CachedPartialTokenSetRatio& operator=(const CachedPartialTokenSetRatio& other)
    {
        if (this != &other) *this = CachedPartialTokenSetRatio(other);
        return *this;
    }
    CachedPartialTokenSetRatio& operator=(CachedPartialTokenSetRatio&&) = default;

private:
    std::vector<CharT1> s1;
    detail::SplittedSentenceView<detail::range_iterator_t<const CharT1*>> tokens_s1;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedPartialTokenSetRatio(const Sentence1& s1) -> CachedPartialTokenSetRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedPartialTokenSetRatio(InputIt1 first1, InputIt1 last1)
    -> CachedPartialTokenSetRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double token_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff = 0);

/**
 * @brief Helper method that returns the maximum of fuzz::token_set_ratio and
 * fuzz::token_sort_ratio (faster than manually executing the two functions)
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double token_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::token_ratio: stores the preprocessed first sequence, so it can be compared
 * with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedTokenRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedTokenRatio(InputIt1 first1, InputIt1 last1)
        : s1(first1, last1),
          s1_tokens(detail::sorted_split(s1.data(), s1.data() + s1.size())),
          s1_sorted(s1_tokens.join()),
          cached_ratio_s1_sorted(s1_sorted)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedTokenRatio(const Sentence1& s1_)
        : CachedTokenRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    CachedTokenRatio(const CachedTokenRatio& other)
        : s1(other.s1),
          s1_tokens(detail::rebase_tokens(other.s1_tokens, other.s1.data(), s1.data())),
          s1_sorted(other.s1_sorted),
          cached_ratio_s1_sorted(other.cached_ratio_s1_sorted)
    {}
    CachedTokenRatio(CachedTokenRatio&&) = default;
    CachedTokenRatio& operator=(const CachedTokenRatio& other)
    {
        if (this != &other) *this = CachedTokenRatio(other);
        return *this;
    }
    CachedTokenRatio& operator=(CachedTokenRatio&&) = default;

private:
    std::vector<CharT1> s1;
    detail::SplittedSentenceView<detail::range_iterator_t<const CharT1*>> s1_tokens;
    std::vector<detail::normalized_char_t<CharT1>> s1_sorted;
    CachedRatio<detail::normalized_char_t<CharT1>> cached_ratio_s1_sorted;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedTokenRatio(const Sentence1& s1) -> CachedTokenRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedTokenRatio(InputIt1 first1, InputIt1 last1) -> CachedTokenRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double partial_token_ratio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                           double score_cutoff = 0);

/**
 * @brief Helper method that returns the maximum of
 * fuzz::partial_token_set_ratio and fuzz::partial_token_sort_ratio (faster than
 * manually executing the two functions)
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double partial_token_ratio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::partial_token_ratio: stores the preprocessed first sequence, so it can be
 * compared with many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedPartialTokenRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedPartialTokenRatio(InputIt1 first1, InputIt1 last1)
        : s1(first1, last1),
          tokens_s1(detail::sorted_split(s1.data(), s1.data() + s1.size())),
          s1_sorted(tokens_s1.join())
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedPartialTokenRatio(const Sentence1& s1_)
        : CachedPartialTokenRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    CachedPartialTokenRatio(const CachedPartialTokenRatio& other)
        : s1(other.s1),
          tokens_s1(detail::rebase_tokens(other.tokens_s1, other.s1.data(), s1.data())),
          s1_sorted(other.s1_sorted)
    {}
    CachedPartialTokenRatio(CachedPartialTokenRatio&&) = default;
    CachedPartialTokenRatio& operator=(const CachedPartialTokenRatio& other)
    {
        if (this != &other) *this = CachedPartialTokenRatio(other);
        return *this;
    }
    CachedPartialTokenRatio& operator=(CachedPartialTokenRatio&&) = default;

private:
    std::vector<CharT1> s1;
    detail::SplittedSentenceView<detail::range_iterator_t<const CharT1*>> tokens_s1;
    std::vector<detail::normalized_char_t<CharT1>> s1_sorted;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedPartialTokenRatio(const Sentence1& s1) -> CachedPartialTokenRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedPartialTokenRatio(InputIt1 first1, InputIt1 last1) -> CachedPartialTokenRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double WRatio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff = 0);

/**
 * @brief Calculates a weighted ratio based on the other ratio algorithms
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double WRatio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

/**
 * @brief Cached version of fuzz::WRatio: stores the preprocessed first sequence, so it can be compared with
 * many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedWRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedWRatio(InputIt1 first1, InputIt1 last1);

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedWRatio(const Sentence1& s1_) : CachedWRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

    CachedWRatio(const CachedWRatio& other)
        : s1(other.s1),
          cached_partial_ratio(other.cached_partial_ratio),
          tokens_s1(detail::rebase_tokens(other.tokens_s1, other.s1.data(), s1.data())),
          s1_sorted(other.s1_sorted),
          blockmap_s1_sorted(other.blockmap_s1_sorted)
    {}
    CachedWRatio(CachedWRatio&&) = default;
    CachedWRatio& operator=(const CachedWRatio& other)
    {
        if (this != &other) *this = CachedWRatio(other);
        return *this;
    }
    CachedWRatio& operator=(CachedWRatio&&) = default;

private:
    // todo somehow implement this using other ratios with creating PatternMatchVector
    // multiple times
    std::vector<CharT1> s1;
    CachedPartialRatio<CharT1> cached_partial_ratio;
    detail::SplittedSentenceView<detail::range_iterator_t<const CharT1*>> tokens_s1;
    std::vector<detail::normalized_char_t<CharT1>> s1_sorted;
    rapidfuzz::detail::BlockPatternMatchVector blockmap_s1_sorted;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedWRatio(const Sentence1& s1) -> CachedWRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedWRatio(InputIt1 first1, InputIt1 last1) -> CachedWRatio<iter_value_t<InputIt1>>;
#endif

/**
 * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
 * @ingroup Fuzz
 */
template <typename InputIt1, typename InputIt2>
double QRatio(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, double score_cutoff = 0);

/**
 * @brief Calculates a quick ratio between two strings using fuzz.ratio
 *
 * @tparam Sentence1 This is a string that can be converted to
 * basic_string_view<char_type>
 * @tparam Sentence2 This is a string that can be converted to
 * basic_string_view<char_type>
 *
 * @param s1 string to compare with s2 (for type info check Template parameters
 * above)
 * @param s2 string to compare with s1 (for type info check Template parameters
 * above)
 * @param score_cutoff Optional argument for a score threshold between 0% and
 * 100%. Matches with a lower score than this number will not be returned.
 * Defaults to 0.
 *
 * @return returns the ratio between s1 and s2 or 0 when ratio < score_cutoff
 */
template <typename Sentence1, typename Sentence2>
double QRatio(const Sentence1& s1, const Sentence2& s2, double score_cutoff = 0);

#ifdef RAPIDFUZZ_SIMD
namespace experimental {
template <int MaxLen>
struct MultiQRatioShort {
public:
    explicit MultiQRatioShort(size_t count) : scorer(count)
    {}

    MultiQRatioShort(const MultiQRatioShort&) = default;
    MultiQRatioShort(MultiQRatioShort&&) = default;
    MultiQRatioShort& operator=(const MultiQRatioShort& other)
    {
        return *this = MultiQRatioShort(other);
    }
    MultiQRatioShort& operator=(MultiQRatioShort&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiRatioShort<MaxLen>::result_count(count);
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
        scorer.insert(first1, last1);
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        similarity(scores, score_count, detail::make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        auto s2_ = detail::make_range(s2);
        if (s2_.empty()) {
            for (size_t i = 0; i < result_count(); ++i)
                scores[i] = 0;

            return;
        }

        scorer.similarity(scores, score_count, s2, score_cutoff);

        for (size_t i = 0; i < str_lens.size(); ++i)
            if (str_lens[i] == 0) scores[i] = 0;
    }

private:
    std::vector<size_t> str_lens;
    MultiRatioShort<MaxLen> scorer;
};

struct MultiQRatioLong {
public:
    explicit MultiQRatioLong(size_t count) : scorer(count)
    {}

    MultiQRatioLong(const MultiQRatioLong&) = default;
    MultiQRatioLong(MultiQRatioLong&&) = default;
    MultiQRatioLong& operator=(const MultiQRatioLong& other)
    {
        return *this = MultiQRatioLong(other);
    }
    MultiQRatioLong& operator=(MultiQRatioLong&&) = default;

    /**
     * @brief result_count() of a scorer for `count` strings, e.g. to size a buffer at compile time
     */
    static constexpr size_t result_count(size_t count)
    {
        return MultiRatioLong::result_count(count);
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
        scorer.insert(first1, last1);
        str_lens.push_back(static_cast<size_t>(std::distance(first1, last1)));
    }

    template <typename InputIt2>
    void similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    double score_cutoff = 0.0) const
    {
        similarity(scores, score_count, detail::make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(double* scores, size_t score_count, const Sentence2& s2, double score_cutoff = 0) const
    {
        if (score_count < result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        auto s2_ = detail::make_range(s2);
        if (s2_.empty()) {
            for (size_t i = 0; i < result_count(); ++i)
                scores[i] = 0;

            return;
        }

        scorer.similarity(scores, score_count, s2, score_cutoff);

        for (size_t i = 0; i < str_lens.size(); ++i)
            if (str_lens[i] == 0) scores[i] = 0;
    }

private:
    std::vector<size_t> str_lens;
    MultiRatioLong scorer;
};
} /* namespace experimental */
#endif

/**
 * @brief Cached version of fuzz::QRatio: stores the preprocessed first sequence, so it can be compared with
 * many sequences faster.
 *
 * @tparam CharT1 character type of the stored sequence
 */
template <typename CharT1>
struct CachedQRatio {
    /**
     * @brief Overload taking the first sequence as iterator range `[first1, last1)`.
     */
    template <typename InputIt1>
    CachedQRatio(InputIt1 first1, InputIt1 last1) : s1(first1, last1), cached_ratio(first1, last1)
    {}

    /**
     * @brief Preprocesses the first sequence.
     * @tparam Sentence1 sequence type with begin() and end()
     * @param s1_ sequence that is compared with the sequences passed to `similarity`
     */
    template <typename Sentence1>
    explicit CachedQRatio(const Sentence1& s1_) : CachedQRatio(detail::to_begin(s1_), detail::to_end(s1_))
    {}

    CachedQRatio(const CachedQRatio&) = default;
    CachedQRatio(CachedQRatio&&) = default;
    CachedQRatio& operator=(const CachedQRatio& other)
    {
        return *this = CachedQRatio(other);
    }
    CachedQRatio& operator=(CachedQRatio&&) = default;

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                      double score_hint = 0.0) const;

    /**
     * @brief Calculates the ratio between the stored sequence and `s2`.
     *
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold between 0 and 100. For a ratio < score_cutoff 0 is returned
     * instead. Default is 0, which deactivates this behaviour.
     * @param score_hint Expected score. Only used to select a faster implementation, never changes the
     * result.
     * @return the ratio as a double between 0 and 100
     */
    template <typename Sentence2>
    double similarity(const Sentence2& s2, double score_cutoff = 0.0, double score_hint = 0.0) const;

private:
    std::vector<CharT1> s1;
    CachedRatio<CharT1> cached_ratio;
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename Sentence1>
explicit CachedQRatio(const Sentence1& s1) -> CachedQRatio<char_type<Sentence1>>;

template <typename InputIt1>
CachedQRatio(InputIt1 first1, InputIt1 last1) -> CachedQRatio<iter_value_t<InputIt1>>;
#endif

/**@}*/

} // namespace fuzz
} // namespace rapidfuzz

#include "rapidfuzz/fuzz_impl.hpp"
