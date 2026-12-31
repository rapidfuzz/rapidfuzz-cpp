/* SPDX-License-Identifier: MIT */
/* Copyright © 2020 Max Bachmann */

#include "rapidfuzz/details/simd.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <type_traits>
#include <utility>

namespace rapidfuzz {
namespace detail {

/* both word lists are sorted, so they can be merged in one pass, if they are ordered the same way. This is not
 * the case for a signed and an unsigned type, since -1 is sorted first, but compares as the largest value */
template <typename CharT1, typename CharT2>
struct has_common_word_order
    : std::integral_constant<bool, std::is_same<CharT1, CharT2>::value ||
                                       (std::is_integral<CharT1>::value && std::is_integral<CharT2>::value &&
                                        std::is_signed<CharT1>::value == std::is_signed<CharT2>::value)> {};

template <typename InputIt1, typename InputIt2>
DecomposedSet<InputIt1, InputIt2, InputIt1> set_decomposition(SplittedSentenceView<InputIt1> a,
                                                              SplittedSentenceView<InputIt2> b,
                                                              std::true_type)
{
    RangeVec<InputIt1> intersection;
    RangeVec<InputIt1> difference_ab;
    RangeVec<InputIt2> difference_ba;

    const auto& words_a = a.words();
    const auto& words_b = b.words();
    size_t i = 0;
    size_t j = 0;
    while (i < words_a.size() && j < words_b.size()) {
        if (words_a[i] < words_b[j])
            difference_ab.push_back(words_a[i++]);
        else if (words_b[j] < words_a[i])
            difference_ba.push_back(words_b[j++]);
        else
            intersection.push_back(words_a[i++]), ++j;
    }
    difference_ab.insert(difference_ab.end(), words_a.begin() + static_cast<ptrdiff_t>(i), words_a.end());
    difference_ba.insert(difference_ba.end(), words_b.begin() + static_cast<ptrdiff_t>(j), words_b.end());

    return {std::move(difference_ab), std::move(difference_ba), std::move(intersection)};
}

template <typename InputIt1, typename InputIt2>
DecomposedSet<InputIt1, InputIt2, InputIt1> set_decomposition(SplittedSentenceView<InputIt1> a,
                                                              SplittedSentenceView<InputIt2> b,
                                                              std::false_type)
{
    RangeVec<InputIt1> intersection;
    RangeVec<InputIt1> difference_ab;
    RangeVec<InputIt2> difference_ba = b.words();

    for (const auto& current_a : a.words()) {
        auto element_b = std::find(difference_ba.begin(), difference_ba.end(), current_a);

        if (element_b != difference_ba.end()) {
            difference_ba.erase(element_b);
            intersection.push_back(current_a);
        }
        else {
            difference_ab.push_back(current_a);
        }
    }

    return {std::move(difference_ab), std::move(difference_ba), std::move(intersection)};
}

template <typename InputIt1, typename InputIt2>
DecomposedSet<InputIt1, InputIt2, InputIt1> set_decomposition(SplittedSentenceView<InputIt1> a,
                                                              SplittedSentenceView<InputIt2> b)
{
    a.dedupe();
    b.dedupe();

    return set_decomposition(std::move(a), std::move(b),
                             has_common_word_order<iter_value_t<InputIt1>, iter_value_t<InputIt2>>());
}

template <class InputIt1, class InputIt2>
std::pair<InputIt1, InputIt2> rf_mismatch(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2)
{
    while (first1 != last1 && first2 != last2 && char_equal(*first1, *first2))
        ++first1, ++first2;

    return std::make_pair(first1, first2);
}

/**
 * @brief length of the common prefix of [a, a + limit) and [b, b + limit)
 */
template <typename InputIt1, typename InputIt2>
size_t common_prefix_length(InputIt1 a, InputIt2 b, size_t limit)
{
    size_t i = 0;
    while (i < limit && char_equal(a[i], b[i]))
        ++i;
    return i;
}

#if defined(RAPIDFUZZ_SIMD)
#    if defined(RAPIDFUZZ_AVX2)
namespace cmp_simd = ::rapidfuzz::detail::simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
namespace cmp_simd = ::rapidfuzz::detail::simd_neon;
#    else
namespace cmp_simd = ::rapidfuzz::detail::simd_sse2;
#    endif
#endif

/* Number of equal characters before the first difference / after the last difference in two words */
template <typename CharT>
inline size_t leading_equal_chars(uint64_t diff)
{
#if defined(RAPIDFUZZ_BIG_ENDIAN)
    return countl_zero(diff) / (8 * sizeof(CharT));
#else
    return countr_zero(diff) / (8 * sizeof(CharT));
#endif
}

template <typename CharT>
inline size_t trailing_equal_chars(uint64_t diff)
{
#if defined(RAPIDFUZZ_BIG_ENDIAN)
    return countr_zero(diff) / (8 * sizeof(CharT));
#else
    return countl_zero(diff) / (8 * sizeof(CharT));
#endif
}

template <typename CharT>
RAPIDFUZZ_NOINLINE size_t common_prefix_length_long(const CharT* a, const CharT* b, size_t limit)
{
    constexpr size_t chars_per_word = sizeof(uint64_t) / sizeof(CharT);

    size_t i = 0;
#if defined(RAPIDFUZZ_SIMD)
    {
        /* the first differing byte is in the first differing character, independent of byte order */
        using vec = cmp_simd::native_simd<uint8_t>;
        constexpr size_t chars_per_vec = vec::size / sizeof(CharT);
        for (; i + chars_per_vec <= limit; i += chars_per_vec) {
            auto different = ~cmp_simd::lane_bits(vec(a + i) == vec(b + i));
            if (different.any()) return i + different.first_set() / sizeof(CharT);
        }
    }
#endif
    for (; i + chars_per_word <= limit; i += chars_per_word) {
        uint64_t x, y;
        std::memcpy(&x, a + i, sizeof(x));
        std::memcpy(&y, b + i, sizeof(y));
        uint64_t diff = x ^ y;
        if (diff != 0) return i + leading_equal_chars<CharT>(diff);
    }

    while (i < limit && char_equal(a[i], b[i]))
        ++i;
    return i;
}

template <typename CharT,
          typename = rapidfuzz::rf_enable_if_t<std::is_integral<CharT>::value && sizeof(CharT) <= 8>>
inline size_t common_prefix_length(const CharT* a, const CharT* b, size_t limit)
{
    constexpr size_t chars_per_word = sizeof(uint64_t) / sizeof(CharT);

    if (limit >= chars_per_word) {
        uint64_t x, y;
        std::memcpy(&x, a, sizeof(x));
        std::memcpy(&y, b, sizeof(y));
        uint64_t diff = x ^ y;
        if (diff != 0) return leading_equal_chars<CharT>(diff);
        return chars_per_word +
               common_prefix_length_long(a + chars_per_word, b + chars_per_word, limit - chars_per_word);
    }

    size_t i = 0;
    while (i < limit && char_equal(a[i], b[i]))
        ++i;
    return i;
}

template <typename CharT>
RAPIDFUZZ_NOINLINE size_t common_suffix_length_long(const CharT* a_end, const CharT* b_end, size_t limit)
{
    constexpr size_t chars_per_word = sizeof(uint64_t) / sizeof(CharT);

    size_t i = 0;
#if defined(RAPIDFUZZ_SIMD)
    {
        using vec = cmp_simd::native_simd<uint8_t>;
        constexpr size_t chars_per_vec = vec::size / sizeof(CharT);
        for (; i + chars_per_vec <= limit; i += chars_per_vec) {
            auto different =
                ~cmp_simd::lane_bits(vec(a_end - i - chars_per_vec) == vec(b_end - i - chars_per_vec));
            if (different.any()) return i + (vec::size - 1 - different.last_set()) / sizeof(CharT);
        }
    }
#endif
    for (; i + chars_per_word <= limit; i += chars_per_word) {
        uint64_t x, y;
        std::memcpy(&x, a_end - i - chars_per_word, sizeof(x));
        std::memcpy(&y, b_end - i - chars_per_word, sizeof(y));
        uint64_t diff = x ^ y;
        if (diff != 0) return i + trailing_equal_chars<CharT>(diff);
    }

    while (i < limit &&
           char_equal(a_end[-static_cast<ptrdiff_t>(i) - 1], b_end[-static_cast<ptrdiff_t>(i) - 1]))
        ++i;
    return i;
}

template <typename CharT,
          typename = rapidfuzz::rf_enable_if_t<std::is_integral<CharT>::value && sizeof(CharT) <= 8>>
inline size_t common_suffix_length(const CharT* a_end, const CharT* b_end, size_t limit)
{
    constexpr size_t chars_per_word = sizeof(uint64_t) / sizeof(CharT);

    if (limit >= chars_per_word) {
        uint64_t x, y;
        std::memcpy(&x, a_end - chars_per_word, sizeof(x));
        std::memcpy(&y, b_end - chars_per_word, sizeof(y));
        uint64_t diff = x ^ y;
        if (diff != 0) return trailing_equal_chars<CharT>(diff);
        return chars_per_word + common_suffix_length_long(a_end - chars_per_word, b_end - chars_per_word,
                                                          limit - chars_per_word);
    }

    size_t i = 0;
    while (i < limit &&
           char_equal(a_end[-static_cast<ptrdiff_t>(i) - 1], b_end[-static_cast<ptrdiff_t>(i) - 1]))
        ++i;
    return i;
}

/* the word based comparison can be used for pointers to the same integral type of at most 8 bytes */
template <typename InputIt1, typename InputIt2, typename = void>
struct use_word_compare : std::false_type {};

template <typename CharT1, typename CharT2>
struct use_word_compare<CharT1*, CharT2*,
                        rapidfuzz::rf_enable_if_t<std::is_integral<CharT1>::value && sizeof(CharT1) <= 8 &&
                                                  std::is_same<typename std::remove_cv<CharT1>::type,
                                                               typename std::remove_cv<CharT2>::type>::value>>
    : std::true_type {};

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<!use_word_compare<InputIt1, InputIt2>::value, size_t>
common_prefix_range(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2)
{
    return static_cast<size_t>(std::distance(first1, rf_mismatch(first1, last1, first2, last2).first));
}

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<use_word_compare<InputIt1, InputIt2>::value, size_t>
common_prefix_range(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2)
{
    size_t limit = static_cast<size_t>(std::min(last1 - first1, last2 - first2));
    return common_prefix_length(static_cast<const iter_value_t<InputIt1>*>(first1),
                                static_cast<const iter_value_t<InputIt1>*>(first2), limit);
}

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<!use_word_compare<InputIt1, InputIt2>::value, size_t>
common_suffix_range(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2)
{
    std::reverse_iterator<InputIt1> rfirst1(last1);
    return static_cast<size_t>(std::distance(
        rfirst1, rf_mismatch(rfirst1, std::reverse_iterator<InputIt1>(first1),
                             std::reverse_iterator<InputIt2>(last2), std::reverse_iterator<InputIt2>(first2))
                     .first));
}

template <typename InputIt1, typename InputIt2>
rapidfuzz::rf_enable_if_t<use_word_compare<InputIt1, InputIt2>::value, size_t>
common_suffix_range(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2)
{
    size_t limit = static_cast<size_t>(std::min(last1 - first1, last2 - first2));
    return common_suffix_length(static_cast<const iter_value_t<InputIt1>*>(last1),
                                static_cast<const iter_value_t<InputIt1>*>(last2), limit);
}

/**
 * Removes common prefix of two string views
 */
template <typename InputIt1, typename InputIt2>
size_t remove_common_prefix(Range<InputIt1>& s1, Range<InputIt2>& s2)
{
    size_t prefix = common_prefix_range(std::begin(s1), std::end(s1), std::begin(s2), std::end(s2));
    s1.remove_prefix(prefix);
    s2.remove_prefix(prefix);
    return prefix;
}

/**
 * Removes common suffix of two string views
 */
template <typename InputIt1, typename InputIt2>
size_t remove_common_suffix(Range<InputIt1>& s1, Range<InputIt2>& s2)
{
    size_t suffix = common_suffix_range(std::begin(s1), std::end(s1), std::begin(s2), std::end(s2));
    s1.remove_suffix(suffix);
    s2.remove_suffix(suffix);
    return suffix;
}

/**
 * Removes common affix of two string views
 */
template <typename InputIt1, typename InputIt2>
StringAffix remove_common_affix(Range<InputIt1>& s1, Range<InputIt2>& s2)
{
    return StringAffix{remove_common_prefix(s1, s2), remove_common_suffix(s1, s2)};
}

template <typename, typename = void>
struct is_space_dispatch_tag : std::integral_constant<int, 0> {};

template <typename CharT>
struct is_space_dispatch_tag<CharT, typename std::enable_if<sizeof(CharT) == 1>::type>
    : std::integral_constant<int, 1> {};

/*
 * Implementation of is_space for char types that are at least 2 Byte in size
 */
template <typename CharT>
bool is_space_impl(const CharT ch, std::integral_constant<int, 0>)
{
    switch (ch) {
    case 0x0009:
    case 0x000A:
    case 0x000B:
    case 0x000C:
    case 0x000D:
    case 0x001C:
    case 0x001D:
    case 0x001E:
    case 0x001F:
    case 0x0020:
    case 0x0085:
    case 0x00A0:
    case 0x1680:
    case 0x2000:
    case 0x2001:
    case 0x2002:
    case 0x2003:
    case 0x2004:
    case 0x2005:
    case 0x2006:
    case 0x2007:
    case 0x2008:
    case 0x2009:
    case 0x200A:
    case 0x2028:
    case 0x2029:
    case 0x202F:
    case 0x205F:
    case 0x3000: return true;
    }
    return false;
}

/*
 * Implementation of is_space for char types that are 1 Byte in size
 */
template <typename CharT>
bool is_space_impl(const CharT ch, std::integral_constant<int, 1>)
{
    /* cast to unsigned, so the case labels are in range for (signed) char */
    switch (static_cast<unsigned char>(ch)) {
    case 0x0009:
    case 0x000A:
    case 0x000B:
    case 0x000C:
    case 0x000D:
    case 0x001C:
    case 0x001D:
    case 0x001E:
    case 0x001F:
    case 0x0020:
    case 0x0085:
    case 0x00A0: return true;
    }
    return false;
}

/*
 * checks whether unicode characters have the bidirectional
 * type 'WS', 'B' or 'S' or the category 'Zs'
 */
template <typename CharT>
bool is_space(const CharT ch)
{
    return is_space_impl(ch, is_space_dispatch_tag<CharT>{});
}

template <typename InputIt, typename CharT>
SplittedSentenceView<canonical_iterator_t<InputIt>> sorted_split(InputIt first_, InputIt last_)
{
    using Iter = canonical_iterator_t<InputIt>;
    Iter first = first_;
    Iter last = last_;
    RangeVec<Iter> splitted;
    auto second = first;

    for (; first != last; first = second + 1) {
        second = std::find_if(first, last, is_space<CharT>);

        if (first != second) {
            splitted.emplace_back(first, second);
        }

        if (second == last) break;
    }

    std::sort(splitted.begin(), splitted.end());

    return SplittedSentenceView<Iter>(std::move(splitted));
}

} // namespace detail
} // namespace rapidfuzz
