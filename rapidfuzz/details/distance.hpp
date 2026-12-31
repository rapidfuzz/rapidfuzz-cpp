/* SPDX-License-Identifier: MIT */
/* Copyright © 2022 Max Bachmann */

#pragma once

#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/common.hpp"
#include "rapidfuzz/details/simd.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>

namespace rapidfuzz {
namespace detail {

template <typename T, typename... Args>
struct NormalizedMetricBase {
    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static double normalized_distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                      Args... args, double score_cutoff, double score_hint)
    {
        return T::_normalized_distance(make_range(first1, last1), make_range(first2, last2),
                                       std::forward<Args>(args)..., score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static double normalized_distance(const Sentence1& s1, const Sentence2& s2, Args... args,
                                      double score_cutoff, double score_hint)
    {
        return T::_normalized_distance(make_range(s1), make_range(s2), std::forward<Args>(args)...,
                                       score_cutoff, score_hint);
    }

    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static double normalized_similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2,
                                        Args... args, double score_cutoff, double score_hint)
    {
        return T::_normalized_similarity(make_range(first1, last1), make_range(first2, last2),
                                         std::forward<Args>(args)..., score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static double normalized_similarity(const Sentence1& s1, const Sentence2& s2, Args... args,
                                        double score_cutoff, double score_hint)
    {
        return T::_normalized_similarity(make_range(s1), make_range(s2), std::forward<Args>(args)...,
                                         score_cutoff, score_hint);
    }

protected:
    template <typename InputIt1, typename InputIt2>
    static double _normalized_distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2, Args... args,
                                       double score_cutoff, double score_hint)
    {
        auto maximum = T::maximum(s1, s2, args...);
        if (maximum == 0) return 0.0;

        auto cutoff_distance = cutoff_norm_dist_to_dist(maximum, score_cutoff);
        auto hint_distance = cutoff_norm_dist_to_dist(maximum, score_hint);
        auto dist = T::_distance(s1, s2, std::forward<Args>(args)..., cutoff_distance, hint_distance);
        double norm_dist = static_cast<double>(dist) / static_cast<double>(maximum);
        return (norm_dist <= score_cutoff) ? norm_dist : 1.0;
    }

    template <typename InputIt1, typename InputIt2>
    static double _normalized_similarity(const Range<InputIt1>& s1, const Range<InputIt2>& s2, Args... args,
                                         double score_cutoff, double score_hint)
    {
        double cutoff_score = cutoff_norm_sim_to_norm_dist(score_cutoff);
        double hint_score = cutoff_norm_sim_to_norm_dist(score_hint);
        auto maximum = T::maximum(s1, s2, args...);
        if (maximum == 0) return (1.0 >= score_cutoff) ? 1.0 : 0.0;

        auto cutoff_distance = cutoff_norm_dist_to_dist(maximum, cutoff_score);
        auto hint_distance = cutoff_norm_dist_to_dist(maximum, hint_score);
        auto sim =
            T::_similarity(s1, s2, std::forward<Args>(args)..., cutoff_dist_to_sim(maximum, cutoff_distance),
                           cutoff_dist_to_sim(maximum, hint_distance));
        double norm_sim = sim_to_norm_sim(sim, maximum);
        return (norm_sim >= score_cutoff) ? norm_sim : 0.0;
    }

    NormalizedMetricBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance, typename... Args>
struct DistanceBase : public NormalizedMetricBase<T, Args...> {
    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static ResType distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, Args... args,
                            ResType score_cutoff, ResType score_hint)
    {
        return T::_distance(make_range(first1, last1), make_range(first2, last2), std::forward<Args>(args)...,
                            score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static ResType distance(const Sentence1& s1, const Sentence2& s2, Args... args, ResType score_cutoff,
                            ResType score_hint)
    {
        return T::_distance(make_range(s1), make_range(s2), std::forward<Args>(args)..., score_cutoff,
                            score_hint);
    }

    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static ResType similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, Args... args,
                              ResType score_cutoff, ResType score_hint)
    {
        return _similarity(make_range(first1, last1), make_range(first2, last2), std::forward<Args>(args)...,
                           score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static ResType similarity(const Sentence1& s1, const Sentence2& s2, Args... args, ResType score_cutoff,
                              ResType score_hint)
    {
        return _similarity(make_range(s1), make_range(s2), std::forward<Args>(args)..., score_cutoff,
                           score_hint);
    }

protected:
    template <typename InputIt1, typename InputIt2>
    static ResType _similarity(Range<InputIt1> s1, Range<InputIt2> s2, Args... args, ResType score_cutoff,
                               ResType score_hint)
    {
        auto maximum = T::maximum(s1, s2, args...);
        if (score_cutoff > maximum) return 0;

        score_hint = std::min(maximum, score_hint);
        ResType cutoff_distance = maximum - score_cutoff;
        ResType hint_distance = maximum - score_hint;
        ResType dist = T::_distance(s1, s2, std::forward<Args>(args)..., cutoff_distance, hint_distance);
        ResType sim = maximum - dist;
        return (sim >= score_cutoff) ? sim : 0;
    }

    DistanceBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance, typename... Args>
struct SimilarityBase : public NormalizedMetricBase<T, Args...> {
    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static ResType distance(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, Args... args,
                            ResType score_cutoff, ResType score_hint)
    {
        return _distance(make_range(first1, last1), make_range(first2, last2), std::forward<Args>(args)...,
                         score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static ResType distance(const Sentence1& s1, const Sentence2& s2, Args... args, ResType score_cutoff,
                            ResType score_hint)
    {
        return _distance(make_range(s1), make_range(s2), std::forward<Args>(args)..., score_cutoff,
                         score_hint);
    }

    template <typename InputIt1, typename InputIt2,
              typename = rapidfuzz::rf_enable_if_t<!std::is_same<InputIt2, double>::value>>
    static ResType similarity(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2, Args... args,
                              ResType score_cutoff, ResType score_hint)
    {
        return T::_similarity(make_range(first1, last1), make_range(first2, last2),
                              std::forward<Args>(args)..., score_cutoff, score_hint);
    }

    template <typename Sentence1, typename Sentence2>
    static ResType similarity(const Sentence1& s1, const Sentence2& s2, Args... args, ResType score_cutoff,
                              ResType score_hint)
    {
        return T::_similarity(make_range(s1), make_range(s2), std::forward<Args>(args)..., score_cutoff,
                              score_hint);
    }

protected:
    template <typename InputIt1, typename InputIt2>
    static ResType _distance(const Range<InputIt1>& s1, const Range<InputIt2>& s2, Args... args,
                             ResType score_cutoff, ResType score_hint)
    {
        auto maximum = T::maximum(s1, s2, args...);
        ResType cutoff_similarity = (maximum >= score_cutoff)
                                        ? cutoff_dist_to_sim<ResType>(maximum, score_cutoff)
                                        : static_cast<ResType>(WorstSimilarity);
        ResType hint_similarity = (maximum >= score_hint) ? cutoff_dist_to_sim<ResType>(maximum, score_hint)
                                                          : static_cast<ResType>(WorstSimilarity);
        ResType sim = T::_similarity(s1, s2, std::forward<Args>(args)..., cutoff_similarity, hint_similarity);
        ResType dist = maximum - sim;
        return _apply_distance_score_cutoff(dist, score_cutoff);
    }

    template <typename U>
    static rapidfuzz::rf_enable_if_t<std::is_floating_point<U>::value, U>
    _apply_distance_score_cutoff(U score, U score_cutoff)
    {
        return (score <= score_cutoff) ? score : 1.0;
    }

    template <typename U>
    static rapidfuzz::rf_enable_if_t<!std::is_floating_point<U>::value, U>
    _apply_distance_score_cutoff(U score, U score_cutoff)
    {
        return (score <= score_cutoff) ? score : score_cutoff + 1;
    }

    SimilarityBase()
    {}
    friend T;
};

template <typename T>
struct CachedNormalizedMetricBase {
    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double normalized_distance(InputIt2 first2, InputIt2 last2, double score_cutoff = 1.0,
                               double score_hint = 1.0) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._normalized_distance(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the normalized distance between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold as a float between 0 and 1.0. For a distance > score_cutoff 1.0 is
     * returned instead. Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return normalized distance as a double between 0.0 and 1.0
     */
    template <typename Sentence2>
    double normalized_distance(const Sentence2& s2, double score_cutoff = 1.0, double score_hint = 1.0) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._normalized_distance(make_range(s2), score_cutoff, score_hint);
    }

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    double normalized_similarity(InputIt2 first2, InputIt2 last2, double score_cutoff = 0.0,
                                 double score_hint = 0.0) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._normalized_similarity(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the normalized similarity between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Score threshold as a float between 0 and 1.0. For a similarity < score_cutoff 0.0
     * is returned instead. Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return normalized similarity as a double between 0.0 and 1.0
     */
    template <typename Sentence2>
    double normalized_similarity(const Sentence2& s2, double score_cutoff = 0.0,
                                 double score_hint = 0.0) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._normalized_similarity(make_range(s2), score_cutoff, score_hint);
    }

protected:
    template <typename InputIt2>
    double _normalized_distance(const Range<InputIt2>& s2, double score_cutoff, double score_hint) const
    {
        const T& derived = static_cast<const T&>(*this);
        auto maximum = derived.maximum(s2);
        if (maximum == 0) return 0.0;

        auto cutoff_distance = cutoff_norm_dist_to_dist(maximum, score_cutoff);
        auto hint_distance = cutoff_norm_dist_to_dist(maximum, score_hint);
        double dist = static_cast<double>(derived._distance(s2, cutoff_distance, hint_distance));
        double norm_dist = dist / static_cast<double>(maximum);
        return (norm_dist <= score_cutoff) ? norm_dist : 1.0;
    }

    template <typename InputIt2>
    double _normalized_similarity(const Range<InputIt2>& s2, double score_cutoff, double score_hint) const
    {
        double cutoff_score = cutoff_norm_sim_to_norm_dist(score_cutoff);
        double hint_score = cutoff_norm_sim_to_norm_dist(score_hint);
        const T& derived = static_cast<const T&>(*this);
        auto maximum = derived.maximum(s2);
        if (maximum == 0) return (1.0 >= score_cutoff) ? 1.0 : 0.0;

        auto cutoff_distance = cutoff_norm_dist_to_dist(maximum, cutoff_score);
        auto hint_distance = cutoff_norm_dist_to_dist(maximum, hint_score);
        auto sim = derived._similarity(s2, cutoff_dist_to_sim(maximum, cutoff_distance),
                                       cutoff_dist_to_sim(maximum, hint_distance));
        double norm_sim = sim_to_norm_sim(sim, maximum);
        return (norm_sim >= score_cutoff) ? norm_sim : 0.0;
    }

    CachedNormalizedMetricBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance>
struct CachedDistanceBase : public CachedNormalizedMetricBase<T> {
    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    ResType distance(InputIt2 first2, InputIt2 last2,
                     ResType score_cutoff = static_cast<ResType>(WorstDistance),
                     ResType score_hint = static_cast<ResType>(WorstDistance)) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._distance(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the distance between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1`
     * is returned instead (1.0 for metrics returning a double). Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return distance
     */
    template <typename Sentence2>
    ResType distance(const Sentence2& s2, ResType score_cutoff = static_cast<ResType>(WorstDistance),
                     ResType score_hint = static_cast<ResType>(WorstDistance)) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._distance(make_range(s2), score_cutoff, score_hint);
    }

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    ResType similarity(InputIt2 first2, InputIt2 last2,
                       ResType score_cutoff = static_cast<ResType>(WorstSimilarity),
                       ResType score_hint = static_cast<ResType>(WorstSimilarity)) const
    {
        return _similarity(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the similarity between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
     * instead. Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return similarity
     */
    template <typename Sentence2>
    ResType similarity(const Sentence2& s2, ResType score_cutoff = static_cast<ResType>(WorstSimilarity),
                       ResType score_hint = static_cast<ResType>(WorstSimilarity)) const
    {
        return _similarity(make_range(s2), score_cutoff, score_hint);
    }

protected:
    template <typename InputIt2>
    ResType _similarity(const Range<InputIt2>& s2, ResType score_cutoff, ResType score_hint) const
    {
        const T& derived = static_cast<const T&>(*this);
        ResType maximum = derived.maximum(s2);
        if (score_cutoff > maximum) return 0;

        score_hint = std::min(maximum, score_hint);
        ResType cutoff_distance = maximum - score_cutoff;
        ResType hint_distance = maximum - score_hint;
        ResType dist = derived._distance(s2, cutoff_distance, hint_distance);
        ResType sim = maximum - dist;
        return (sim >= score_cutoff) ? sim : 0;
    }

    CachedDistanceBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance>
struct CachedSimilarityBase : public CachedNormalizedMetricBase<T> {
    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    ResType distance(InputIt2 first2, InputIt2 last2,
                     ResType score_cutoff = static_cast<ResType>(WorstDistance),
                     ResType score_hint = static_cast<ResType>(WorstDistance)) const
    {
        return _distance(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the distance between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Maximum distance that is of interest. If the distance is larger, `score_cutoff + 1`
     * is returned instead (1.0 for metrics returning a double). Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return distance
     */
    template <typename Sentence2>
    ResType distance(const Sentence2& s2, ResType score_cutoff = static_cast<ResType>(WorstDistance),
                     ResType score_hint = static_cast<ResType>(WorstDistance)) const
    {
        return _distance(make_range(s2), score_cutoff, score_hint);
    }

    /**
     * @brief Overload taking the second sequence as iterator range `[first2, last2)`.
     */
    template <typename InputIt2>
    ResType similarity(InputIt2 first2, InputIt2 last2,
                       ResType score_cutoff = static_cast<ResType>(WorstSimilarity),
                       ResType score_hint = static_cast<ResType>(WorstSimilarity)) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._similarity(make_range(first2, last2), score_cutoff, score_hint);
    }

    /**
     * @brief Calculates the similarity between the stored sequence and `s2`.
     * @tparam Sentence2 sequence type with begin() and end()
     * @param s2 second sequence
     * @param score_cutoff Minimum similarity that is of interest. If the similarity is lower, 0 is returned
     * instead. Default deactivates this behaviour.
     * @param score_hint Expected result. Only used to select a faster implementation, never changes the
     * result. Default deactivates this behaviour.
     * @return similarity
     */
    template <typename Sentence2>
    ResType similarity(const Sentence2& s2, ResType score_cutoff = static_cast<ResType>(WorstSimilarity),
                       ResType score_hint = static_cast<ResType>(WorstSimilarity)) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived._similarity(make_range(s2), score_cutoff, score_hint);
    }

protected:
    template <typename InputIt2>
    ResType _distance(const Range<InputIt2>& s2, ResType score_cutoff, ResType score_hint) const
    {
        const T& derived = static_cast<const T&>(*this);
        ResType maximum = derived.maximum(s2);
        ResType cutoff_similarity =
            (maximum > score_cutoff) ? cutoff_dist_to_sim<ResType>(maximum, score_cutoff) : 0;
        ResType hint_similarity =
            (maximum > score_hint) ? cutoff_dist_to_sim<ResType>(maximum, score_hint) : 0;
        ResType sim = derived._similarity(s2, cutoff_similarity, hint_similarity);
        ResType dist = maximum - sim;
        return _apply_distance_score_cutoff(dist, score_cutoff);
    }

    template <typename U>
    static rapidfuzz::rf_enable_if_t<std::is_floating_point<U>::value, U>
    _apply_distance_score_cutoff(U score, U score_cutoff)
    {
        return (score <= score_cutoff) ? score : 1.0;
    }

    template <typename U>
    static rapidfuzz::rf_enable_if_t<!std::is_floating_point<U>::value, U>
    _apply_distance_score_cutoff(U score, U score_cutoff)
    {
        return (score <= score_cutoff) ? score : score_cutoff + 1;
    }

    CachedSimilarityBase()
    {}
    friend T;
};

template <typename T, typename ResType>
struct MultiNormalizedMetricBase {
    template <typename InputIt2>
    void normalized_distance(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                             double score_cutoff = 1.0) const
    {
        _normalized_distance(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void normalized_distance(double* scores, size_t score_count, const Sentence2& s2,
                             double score_cutoff = 1.0) const
    {
        _normalized_distance(scores, score_count, make_range(s2), score_cutoff);
    }

    template <typename InputIt2>
    void normalized_similarity(double* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                               double score_cutoff = 0.0) const
    {
        _normalized_similarity(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void normalized_similarity(double* scores, size_t score_count, const Sentence2& s2,
                               double score_cutoff = 0.0) const
    {
        _normalized_similarity(scores, score_count, make_range(s2), score_cutoff);
    }

protected:
    /* shortest and longest inserted string, recorded by the scorers in insert */
    size_t min_len = std::numeric_limits<size_t>::max();
    size_t max_len = 0;

    void track_len(size_t len)
    {
        min_len = std::min(min_len, len);
        max_len = std::max(max_len, len);
    }

    template <typename Convert, typename Keep>
    bool length_skip(size_t len2, Convert convert, Keep keep) const
    {
        if (min_len > max_len) return false;
        const T& derived = static_cast<const T&>(*this);
        size_t len1 = std::min(std::max(len2, min_len), max_len);
        return !keep(convert(derived.length_best_score(len1, len2), derived.length_maximum(len1, len2)));
    }

    template <typename U>
    void fill_scores(U* scores, U value) const
    {
        const T& derived = static_cast<const T&>(*this);
        std::fill(scores, scores + derived.result_count(), value);
    }

    template <typename InputIt2, typename U, typename Convert, typename Keep>
    void _converted_scores(U* scores, size_t score_count, const Range<InputIt2>& s2, ResType dist_cutoff,
                           Convert convert, Keep keep, U fill) const
    {
        const T& derived = static_cast<const T&>(*this);
        if (score_count < derived.result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        if (length_skip(s2.size(), convert, keep)) {
            fill_scores(scores, fill);
            return;
        }

        // reinterpretation only works when the types have the same size
        ResType* native = nullptr;

        RAPIDFUZZ_IF_CONSTEXPR (sizeof(U) == sizeof(ResType))
            native = reinterpret_cast<ResType*>(scores);
        else
            native = new ResType[derived.result_count()];

        derived._native_scores(native, s2, dist_cutoff);

        for (size_t i = 0; i < derived.get_input_count(); ++i) {
            U score = convert(native[i], derived.maximum(i, s2));
            scores[i] = keep(score) ? score : fill;
        }

        RAPIDFUZZ_IF_CONSTEXPR (sizeof(U) != sizeof(ResType)) delete[] native;
    }

    static double norm_distance(ResType dist, ResType maximum)
    {
        return (maximum != 0) ? static_cast<double>(dist) / static_cast<double>(maximum) : 0.0;
    }

    /* the maximum is monotonic in the length, so the longest string gives the largest distance cutoff */
    template <typename InputIt2>
    ResType longest_maximum(const Range<InputIt2>& s2) const
    {
        const T& derived = static_cast<const T&>(*this);
        return derived.length_maximum(max_len, s2.size());
    }

    template <typename InputIt2>
    void _normalized_distance(double* scores, size_t score_count, const Range<InputIt2>& s2,
                              double score_cutoff = 1.0) const
    {
        _converted_scores(
            scores, score_count, s2, cutoff_norm_dist_to_dist<ResType>(longest_maximum(s2), score_cutoff),
            [](ResType native, ResType maximum) {
                return norm_distance(T::to_distance(native, maximum), maximum);
            },
            [score_cutoff](double norm_dist) { return norm_dist <= score_cutoff; }, 1.0);
    }

    template <typename InputIt2>
    void _normalized_similarity(double* scores, size_t score_count, const Range<InputIt2>& s2,
                                double score_cutoff) const
    {
        _converted_scores(
            scores, score_count, s2,
            cutoff_norm_dist_to_dist<ResType>(longest_maximum(s2),
                                              cutoff_norm_sim_to_norm_dist(score_cutoff)),
            [](ResType native, ResType maximum) {
                return sim_to_norm_sim(T::to_similarity(native, maximum), maximum);
            },
            [score_cutoff](double norm_sim) { return norm_sim >= score_cutoff; }, 0.0);
    }

    template <typename U = ResType>
    static rapidfuzz::rf_enable_if_t<std::is_floating_point<U>::value, U> distance_fill(U)
    {
        return 1.0;
    }

    template <typename U = ResType>
    static rapidfuzz::rf_enable_if_t<!std::is_floating_point<U>::value, U> distance_fill(U score_cutoff)
    {
        return score_cutoff + 1;
    }

    MultiNormalizedMetricBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance>
struct MultiDistanceBase : public MultiNormalizedMetricBase<T, ResType> {
    template <typename InputIt2>
    void distance(ResType* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                  ResType score_cutoff = static_cast<ResType>(WorstDistance)) const
    {
        _checked_distance(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void distance(ResType* scores, size_t score_count, const Sentence2& s2,
                  ResType score_cutoff = static_cast<ResType>(WorstDistance)) const
    {
        _checked_distance(scores, score_count, make_range(s2), score_cutoff);
    }

    template <typename InputIt2>
    void similarity(ResType* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    ResType score_cutoff = static_cast<ResType>(WorstSimilarity)) const
    {
        _similarity(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(ResType* scores, size_t score_count, const Sentence2& s2,
                    ResType score_cutoff = static_cast<ResType>(WorstSimilarity)) const
    {
        _similarity(scores, score_count, make_range(s2), score_cutoff);
    }

protected:
    static ResType to_distance(ResType dist, ResType)
    {
        return dist;
    }

    static ResType to_similarity(ResType dist, ResType maximum)
    {
        return maximum - dist;
    }

    template <typename InputIt2>
    void _native_scores(ResType* scores, const Range<InputIt2>& s2, ResType dist_cutoff) const
    {
        const T& derived = static_cast<const T&>(*this);
        derived._distance(scores, derived.result_count(), s2, dist_cutoff);
    }

    template <typename InputIt2>
    void _checked_distance(ResType* scores, size_t score_count, const Range<InputIt2>& s2,
                           ResType score_cutoff) const
    {
        const T& derived = static_cast<const T&>(*this);
        if (score_count < derived.result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        if (this->length_skip(
                s2.size(), [](ResType dist, ResType) { return dist; },
                [score_cutoff](ResType dist) { return dist <= score_cutoff; }))
        {
            this->fill_scores(scores, this->distance_fill(score_cutoff));
            return;
        }

        derived._distance(scores, derived.result_count(), s2, score_cutoff);
    }

    template <typename InputIt2>
    void _similarity(ResType* scores, size_t score_count, const Range<InputIt2>& s2,
                     ResType score_cutoff) const
    {
        ResType maximum = static_cast<const T&>(*this).length_maximum(this->max_len, s2.size());
        ResType dist_cutoff = (maximum > score_cutoff) ? maximum - score_cutoff : 0;

        this->_converted_scores(
            scores, score_count, s2, dist_cutoff,
            [](ResType dist, ResType max_dist) { return (dist <= max_dist) ? max_dist - dist : 0; },
            [score_cutoff](ResType sim) { return sim >= score_cutoff; }, ResType(0));
    }

    MultiDistanceBase()
    {}
    friend T;
};

template <typename T, typename ResType, int64_t WorstSimilarity, int64_t WorstDistance>
struct MultiSimilarityBase : public MultiNormalizedMetricBase<T, ResType> {
    template <typename InputIt2>
    void distance(ResType* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                  ResType score_cutoff = static_cast<ResType>(WorstDistance)) const
    {
        _distance(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void distance(ResType* scores, size_t score_count, const Sentence2& s2,
                  ResType score_cutoff = static_cast<ResType>(WorstDistance)) const
    {
        _distance(scores, score_count, make_range(s2), score_cutoff);
    }

    template <typename InputIt2>
    void similarity(ResType* scores, size_t score_count, InputIt2 first2, InputIt2 last2,
                    ResType score_cutoff = static_cast<ResType>(WorstSimilarity)) const
    {
        _checked_similarity(scores, score_count, make_range(first2, last2), score_cutoff);
    }

    template <typename Sentence2>
    void similarity(ResType* scores, size_t score_count, const Sentence2& s2,
                    ResType score_cutoff = static_cast<ResType>(WorstSimilarity)) const
    {
        _checked_similarity(scores, score_count, make_range(s2), score_cutoff);
    }

protected:
    static ResType to_distance(ResType sim, ResType maximum)
    {
        return maximum - sim;
    }

    static ResType to_similarity(ResType sim, ResType)
    {
        return sim;
    }

    template <typename InputIt2>
    void _native_scores(ResType* scores, const Range<InputIt2>& s2, ResType dist_cutoff) const
    {
        const T& derived = static_cast<const T&>(*this);
        ResType maximum = derived.length_maximum(this->min_len, s2.size());
        ResType sim_cutoff = (maximum > dist_cutoff) ? cutoff_dist_to_sim<ResType>(maximum, dist_cutoff) : 0;
        derived._similarity(scores, derived.result_count(), s2, sim_cutoff);
    }

    template <typename InputIt2>
    void _checked_similarity(ResType* scores, size_t score_count, const Range<InputIt2>& s2,
                             ResType score_cutoff) const
    {
        const T& derived = static_cast<const T&>(*this);
        if (score_count < derived.result_count())
            throw std::invalid_argument("scores has to have >= result_count() elements");

        if (this->length_skip(
                s2.size(), [](ResType sim, ResType) { return sim; },
                [score_cutoff](ResType sim) { return sim >= score_cutoff; }))
        {
            this->fill_scores(scores, ResType(0));
            return;
        }

        derived._similarity(scores, derived.result_count(), s2, score_cutoff);
    }

    template <typename InputIt2>
    void _distance(ResType* scores, size_t score_count, const Range<InputIt2>& s2, ResType score_cutoff) const
    {
        this->_converted_scores(
            scores, score_count, s2, score_cutoff, &MultiSimilarityBase::to_distance,
            [score_cutoff](ResType dist) { return dist <= score_cutoff; }, this->distance_fill(score_cutoff));
    }

    MultiSimilarityBase()
    {}
    friend T;
};

} // namespace detail
} // namespace rapidfuzz
