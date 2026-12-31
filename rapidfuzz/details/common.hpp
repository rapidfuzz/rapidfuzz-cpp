/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#pragma once
#include "rapidfuzz/details/Editops.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/SplittedSentenceView.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/type_traits.hpp"
#include "rapidfuzz/details/types.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

#if defined(__APPLE__) && !defined(_LIBCPP_HAS_C11_FEATURES)
#    include <mm_malloc.h>
#endif

namespace rapidfuzz {
namespace detail {

template <typename InputIt1, typename InputIt2, typename InputIt3>
struct DecomposedSet {
    SplittedSentenceView<InputIt1> difference_ab;
    SplittedSentenceView<InputIt2> difference_ba;
    SplittedSentenceView<InputIt3> intersection;
    DecomposedSet(SplittedSentenceView<InputIt1> diff_ab, SplittedSentenceView<InputIt2> diff_ba,
                  SplittedSentenceView<InputIt3> intersect)
        : difference_ab(std::move(diff_ab)),
          difference_ba(std::move(diff_ba)),
          intersection(std::move(intersect))
    {}
};

static inline size_t abs_diff(size_t a, size_t b)
{
    return a > b ? a - b : b - a;
}

template <typename TO, typename FROM>
TO opt_static_cast(const FROM& value)
{
    /* calling the cast through this template function somehow avoids useless cast warnings */
    return static_cast<TO>(value);
}

/*
 * Inlinable replacement for std::nextafter(x, -/+inf) (a libm call). NaN and inf cutoffs are not
 * allowed: unlike std::nextafter, they are not special-cased and give an unspecified result.
 */
static inline double cutoff_step_down(double x)
{
    uint64_t bits;
    std::memcpy(&bits, &x, sizeof(bits));
    if ((bits & 0x7FFFFFFFFFFFFFFFULL) == 0) return -std::numeric_limits<double>::denorm_min();
    bits = (bits >> 63) ? bits + 1 : bits - 1;
    std::memcpy(&x, &bits, sizeof(x));
    return x;
}

static inline double cutoff_step_up(double x)
{
    uint64_t bits;
    std::memcpy(&bits, &x, sizeof(bits));
    if ((bits & 0x7FFFFFFFFFFFFFFFULL) == 0) return std::numeric_limits<double>::denorm_min();
    bits = (bits >> 63) ? bits - 1 : bits + 1;
    std::memcpy(&x, &bits, sizeof(x));
    return x;
}

/* lower bound (percent, 0-100) -> lower bound (normalized similarity, 0-1) */
static inline double cutoff_percent_to_norm_sim(double percent_cutoff)
{
    return std::max(0.0, cutoff_step_down(percent_cutoff / 100.0));
}

/* lower bound (normalized similarity) -> upper bound (normalized distance) */
static inline double cutoff_norm_sim_to_norm_dist(double norm_sim_cutoff)
{
    return std::min(1.0, std::max(0.0, 1.0 - cutoff_step_down(norm_sim_cutoff)));
}

/* lower bound (percent) -> upper bound (normalized distance) */
static inline double cutoff_percent_to_norm_dist(double percent_cutoff)
{
    return cutoff_norm_sim_to_norm_dist(cutoff_percent_to_norm_sim(percent_cutoff));
}

/* upper bound (normalized distance) -> upper bound (distance) */
template <typename T>
static inline rapidfuzz::rf_enable_if_t<std::is_floating_point<T>::value, T>
cutoff_norm_dist_to_dist(T maximum, double norm_dist_cutoff)
{
    double dist = cutoff_step_up(static_cast<double>(maximum) * norm_dist_cutoff);
    return static_cast<T>(std::min(static_cast<double>(maximum), dist));
}

template <typename T>
static inline rapidfuzz::rf_enable_if_t<!std::is_floating_point<T>::value, T>
cutoff_norm_dist_to_dist(T maximum, double norm_dist_cutoff)
{
    double dist = cutoff_step_up(static_cast<double>(maximum) * norm_dist_cutoff);
    /* clamped to [0, maximum], so truncation is equivalent to floor and avoids the call */
    return static_cast<T>(std::max(0.0, std::min(static_cast<double>(maximum), dist)));
}

template <typename T>
static inline double sim_to_norm_sim(T sim, T maximum)
{
    return (maximum != 0) ? static_cast<double>(sim) / static_cast<double>(maximum) : 1.0;
}

/* lower bound of a score -> lower bound of the score before it is multiplied by scale */
static inline double cutoff_unscale(double score_cutoff, double scale)
{
    return cutoff_step_down(score_cutoff / scale);
}

/* lower bound (percent) -> upper bound (distance) */
template <typename T>
static inline T cutoff_percent_to_dist(T maximum, double percent_cutoff)
{
    return cutoff_norm_dist_to_dist(maximum, cutoff_percent_to_norm_dist(percent_cutoff));
}

/* upper bound (distance) -> lower bound (similarity) */
template <typename T>
static inline rapidfuzz::rf_enable_if_t<std::is_floating_point<T>::value, T> cutoff_dist_to_sim(T maximum,
                                                                                                T dist_cutoff)
{
    return std::max(static_cast<T>(0), static_cast<T>(maximum - cutoff_step_up(dist_cutoff)));
}

template <typename T>
static inline rapidfuzz::rf_enable_if_t<!std::is_floating_point<T>::value, T>
cutoff_dist_to_sim(T maximum, T dist_cutoff)
{
    return maximum - dist_cutoff;
}

template <typename InputIt1, typename InputIt2>
DecomposedSet<InputIt1, InputIt2, InputIt1> set_decomposition(SplittedSentenceView<InputIt1> a,
                                                              SplittedSentenceView<InputIt2> b);

template <typename InputIt1, typename InputIt2>
StringAffix remove_common_affix(Range<InputIt1>& s1, Range<InputIt2>& s2);

template <typename InputIt1, typename InputIt2>
size_t remove_common_prefix(Range<InputIt1>& s1, Range<InputIt2>& s2);

template <typename InputIt1, typename InputIt2>
size_t remove_common_suffix(Range<InputIt1>& s1, Range<InputIt2>& s2);

/* raw pointers are always returned as pointers to const (see canonical_iterator) */
template <typename InputIt, typename CharT = iter_value_t<InputIt>>
SplittedSentenceView<canonical_iterator_t<InputIt>> sorted_split(InputIt first, InputIt last);

static inline void* rf_aligned_alloc(size_t alignment, size_t size)
{
#if defined(_WIN32)
    return _aligned_malloc(size, alignment);
#elif defined(__APPLE__) && !defined(_LIBCPP_HAS_C11_FEATURES)
    return _mm_malloc(size, alignment);
#elif defined(__ANDROID__) && __ANDROID_API__ > 16
    void* ptr = nullptr;
    return posix_memalign(&ptr, alignment, size) ? nullptr : ptr;
#else
    return aligned_alloc(alignment, size);
#endif
}

static inline void rf_aligned_free(void* ptr)
{
#if defined(_WIN32)
    _aligned_free(ptr);
#elif defined(__APPLE__) && !defined(_LIBCPP_HAS_C11_FEATURES)
    _mm_free(ptr);
#else
    free(ptr);
#endif
}

} // namespace detail
} // namespace rapidfuzz

#include "rapidfuzz/details/common_impl.hpp"
