/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2022 Max Bachmann */

#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <sys/types.h>
#include <type_traits>
#include <utility>
#include <vector>
#if defined(__has_include)
#    if __has_include(<version>)
#        include <version>
#    endif
#endif
#ifdef __cpp_lib_string_view
#    include <string_view>
#endif

#include "rapidfuzz/details/config.hpp"
#include "rapidfuzz/details/type_traits.hpp"

namespace rapidfuzz {
namespace detail {

static inline void assume(bool b)
{
#if defined(__clang__)
    __builtin_assume(b);
#elif defined(__GNUC__) || defined(__GNUG__)
    if (!b) __builtin_unreachable();
#elif defined(_MSC_VER)
    __assume(b);
#endif
}

/* backport of std::void_t from C++17 */
template <typename...>
struct make_void {
    using type = void;
};

template <typename T>
using remove_cvref_t = typename std::remove_cv<typename std::remove_reference<T>::type>::type;

/*
 * Standard containers with contiguous storage are converted to pointers, since algorithms can compare
 * multiple characters at once for pointers. For any other type data() does not guarantee that
 * [data(), data() + size()) are the elements of [begin(), end()) (strided views, windows), so it is iterated.
 */
template <typename T>
struct is_contiguous_container : std::false_type {};

template <typename CharT, typename Traits, typename Alloc>
struct is_contiguous_container<std::basic_string<CharT, Traits, Alloc>> : std::true_type {};

#ifdef __cpp_lib_string_view
template <typename CharT, typename Traits>
struct is_contiguous_container<std::basic_string_view<CharT, Traits>> : std::true_type {};
#endif

template <typename T, typename Alloc>
struct is_contiguous_container<std::vector<T, Alloc>> : std::true_type {};

template <typename Alloc>
struct is_contiguous_container<std::vector<bool, Alloc>> : std::false_type {};

template <typename T, size_t N>
struct is_contiguous_container<std::array<T, N>> : std::true_type {};

template <typename T>
struct has_contiguous_data : is_contiguous_container<remove_cvref_t<T>> {};

namespace to_begin_detail {
using std::begin;

template <typename CharT>
CharT* to_begin(CharT* s)
{
    return s;
}

template <typename T>
auto to_begin(T& x) -> rapidfuzz::rf_enable_if_t<has_contiguous_data<T>::value, decltype(x.data())>
{
    return x.data();
}

template <typename T>
auto to_begin(T& x) -> rapidfuzz::rf_enable_if_t<!has_contiguous_data<T>::value, decltype(begin(x))>
{
    return begin(x);
}
} // namespace to_begin_detail

using to_begin_detail::to_begin;

namespace to_end_detail {
using std::end;

template <typename T>
void to_end(T* const&) = delete;

/* the character types, which have string literals */
template <typename CharT>
struct is_literal_character
    : std::integral_constant<bool, std::is_same<CharT, char>::value || std::is_same<CharT, wchar_t>::value ||
                                       std::is_same<CharT, char16_t>::value ||
                                       std::is_same<CharT, char32_t>::value
#ifdef __cpp_char8_t
                                       || std::is_same<CharT, char8_t>::value
#endif
                             > {
};

/* arrays of the types of string literals end at the first zero, but never behind their last element.
 * Other arrays are used completely */
template <typename CharT, size_t N>
CharT* to_end(CharT (&arr)[N])
{
    CharT* s = arr;
    CharT* last = arr + N;
    if (!is_literal_character<typename std::remove_cv<CharT>::type>::value) return last;

    while (s != last && *s != 0)
        ++s;

    return s;
}

template <typename T>
auto to_end(T& x) -> rapidfuzz::rf_enable_if_t<has_contiguous_data<T>::value && !std::is_array<T>::value,
                                               decltype(x.data())>
{
    return x.data() + static_cast<ptrdiff_t>(x.size());
}

template <typename T>
auto to_end(T& x)
    -> rapidfuzz::rf_enable_if_t<!has_contiguous_data<T>::value && !std::is_array<T>::value, decltype(end(x))>
{
    return end(x);
}
} // namespace to_end_detail

using to_end_detail::to_end;

/*
 * Ranges are read-only, so `T*` and `const T*` behave identically. To make
 * sure the algorithms are only instantiated once for both (e.g. for the
 * cached scorers, which hold their string in a `const` member, and for the
 * uncached functions called with `T*`), a Range over a raw pointer always
 * uses `const T*` (enforced by a static_assert in Range). Use MutableRange
 * for output buffers.
 */
template <typename Iter>
struct canonical_iterator {
    using type = Iter;
};

template <typename T>
struct canonical_iterator<T*> {
    using type = const T*;
};

template <typename Iter>
using canonical_iterator_t = typename canonical_iterator<Iter>::type;

/*
 * std::advance and std::prev do nothing for negative distances when the iterator category is
 * input_iterator_tag. C++20 views (e.g. views::transform with a function returning by value) are tagged this
 * way, but can still be decremented.
 */
template <typename Iter>
void retreat(Iter& it, ptrdiff_t n, std::random_access_iterator_tag)
{
    it -= n;
}

template <typename Iter>
void retreat(Iter& it, ptrdiff_t n, std::input_iterator_tag)
{
    for (; n > 0; --n)
        --it;
}

template <typename Iter>
void retreat(Iter& it, ptrdiff_t n)
{
    retreat(it, n, typename std::iterator_traits<Iter>::iterator_category());
}

template <typename Iter>
class Range {
    static_assert(std::is_same<Iter, canonical_iterator_t<Iter>>::value,
                  "Range over a raw pointer has to use a pointer to const (use MutableRange for output "
                  "buffers). This avoids instantiating every algorithm twice for T* and const T*");

    Iter _first;
    Iter _last;
    size_t _size;

public:
    using value_type = typename std::iterator_traits<Iter>::value_type;
    using iterator = Iter;
    using reverse_iterator = std::reverse_iterator<iterator>;

    Range(Iter first, Iter last) : _first(first), _last(last)
    {
        assert(std::distance(_first, _last) >= 0);
        _size = static_cast<size_t>(std::distance(_first, _last));
    }

    Range(Iter first, Iter last, size_t size) : _first(first), _last(last), _size(size)
    {}

    template <typename T>
    Range(T& x) : Range(to_begin(x), to_end(x))
    {}

    iterator begin() const noexcept
    {
        return _first;
    }
    iterator end() const noexcept
    {
        return _last;
    }

    reverse_iterator rbegin() const noexcept
    {
        return reverse_iterator(end());
    }
    reverse_iterator rend() const noexcept
    {
        return reverse_iterator(begin());
    }

    size_t size() const
    {
        return _size;
    }

    bool empty() const
    {
        return size() == 0;
    }
    explicit operator bool() const
    {
        return !empty();
    }

    template <typename... Dummy, typename IterCopy = Iter,
              typename = rapidfuzz::rf_enable_if_t<
                  std::is_base_of<std::random_access_iterator_tag,
                                  typename std::iterator_traits<IterCopy>::iterator_category>::value>>
    auto operator[](size_t n) const -> decltype(std::declval<const IterCopy&>()[std::declval<ptrdiff_t>()])
    {
        return _first[static_cast<ptrdiff_t>(n)];
    }

    void remove_prefix(size_t n)
    {
        std::advance(_first, static_cast<ptrdiff_t>(n));
        _size -= n;
    }

    void remove_suffix(size_t n)
    {
        retreat(_last, static_cast<ptrdiff_t>(n));
        _size -= n;
    }

    Range subseq(size_t pos = 0, size_t count = std::numeric_limits<size_t>::max())
    {
        if (pos > size()) throw std::out_of_range("Index out of range in Range::substr");

        Range res = *this;
        res.remove_prefix(pos);
        if (count < res.size()) res.remove_suffix(res.size() - count);

        return res;
    }

    auto front() const -> decltype(*_first)
    {
        return *_first;
    }

    template <typename IterCopy = Iter,
              rapidfuzz::rf_enable_if_t<
                  std::is_base_of<std::random_access_iterator_tag,
                                  typename std::iterator_traits<IterCopy>::iterator_category>::value,
                  int> = 0>
    auto back() const -> decltype(std::declval<const IterCopy&>()[std::declval<ptrdiff_t>()])
    {
        return _first[static_cast<ptrdiff_t>(_size) - 1];
    }

    template <typename IterCopy = Iter,
              rapidfuzz::rf_enable_if_t<
                  !std::is_base_of<std::random_access_iterator_tag,
                                   typename std::iterator_traits<IterCopy>::iterator_category>::value,
                  int> = 0>
    value_type back() const
    {
        Iter it = _last;
        retreat(it, 1);
        return *it;
    }

    Range<reverse_iterator> reversed() const
    {
        return {rbegin(), rend(), _size};
    }

    friend std::ostream& operator<<(std::ostream& os, const Range& seq)
    {
        os << "[";
        for (auto x : seq)
            os << static_cast<uint64_t>(x) << ", ";
        os << "]";
        return os;
    }
};

#ifdef RAPIDFUZZ_DEDUCTION_GUIDES
template <typename T>
Range(T*, T*) -> Range<const T*>;

template <typename T>
Range(T&) -> Range<canonical_iterator_t<decltype(to_begin(std::declval<T&>()))>>;
#endif

template <typename T>
class MutableRange {
    T* _first;
    size_t _size;

public:
    MutableRange(T* first, size_t size) : _first(first), _size(size)
    {}

    T* begin() const noexcept
    {
        return _first;
    }
    T* end() const noexcept
    {
        return _first + _size;
    }
    size_t size() const noexcept
    {
        return _size;
    }
    T& operator[](size_t n) const
    {
        return _first[n];
    }
};

/*
 * Plain `char` is signed on some platforms (e.g. x86), but is always treated as a value between 0 and 255 by
 * the pattern match vectors and hashmaps. All other comparisons (affix removal, editops traceback, ...) have
 * to agree with them, otherwise the algorithms get inconsistent results
 */
template <typename Iter>
class UnsignedCharIterator {
    Iter _it;

public:
    using iterator_category = typename std::iterator_traits<Iter>::iterator_category;
    using value_type = unsigned char;
    using difference_type = typename std::iterator_traits<Iter>::difference_type;
    using pointer = const unsigned char*;
    using reference = unsigned char;

    UnsignedCharIterator() = default;
    explicit UnsignedCharIterator(Iter it) : _it(it)
    {}

    unsigned char operator*() const
    {
        return static_cast<unsigned char>(*_it);
    }
    unsigned char operator[](difference_type n) const
    {
        return static_cast<unsigned char>(_it[n]);
    }

    UnsignedCharIterator& operator++()
    {
        ++_it;
        return *this;
    }
    UnsignedCharIterator operator++(int)
    {
        UnsignedCharIterator tmp = *this;
        ++_it;
        return tmp;
    }
    UnsignedCharIterator& operator--()
    {
        --_it;
        return *this;
    }
    UnsignedCharIterator operator--(int)
    {
        UnsignedCharIterator tmp = *this;
        --_it;
        return tmp;
    }
    UnsignedCharIterator& operator+=(difference_type n)
    {
        _it += n;
        return *this;
    }
    UnsignedCharIterator& operator-=(difference_type n)
    {
        _it -= n;
        return *this;
    }
    friend UnsignedCharIterator operator+(UnsignedCharIterator a, difference_type n)
    {
        return a += n;
    }
    friend UnsignedCharIterator operator+(difference_type n, UnsignedCharIterator a)
    {
        return a += n;
    }
    friend UnsignedCharIterator operator-(UnsignedCharIterator a, difference_type n)
    {
        return a -= n;
    }
    friend difference_type operator-(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it - b._it;
    }
    friend bool operator==(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it == b._it;
    }
    friend bool operator!=(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it != b._it;
    }
    friend bool operator<(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it < b._it;
    }
    friend bool operator>(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it > b._it;
    }
    friend bool operator<=(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it <= b._it;
    }
    friend bool operator>=(const UnsignedCharIterator& a, const UnsignedCharIterator& b)
    {
        return a._it >= b._it;
    }
};

template <typename Iter, typename = void>
struct range_iterator {
    using type = Iter;
    static type apply(Iter it)
    {
        return it;
    }
};

template <>
struct range_iterator<const char*, void> {
    using type = const unsigned char*;
    static type apply(const char* it)
    {
        return reinterpret_cast<type>(it);
    }
};

template <typename Iter>
struct range_iterator<
    Iter, rapidfuzz::rf_enable_if_t<
              !std::is_pointer<Iter>::value &&
              std::is_same<remove_cvref_t<typename std::iterator_traits<Iter>::value_type>, char>::value>> {
    using type = UnsignedCharIterator<Iter>;
    static type apply(Iter it)
    {
        return type(it);
    }
};

/*
 * Compares characters like the pattern match vectors, which use static_cast<uint64_t>(ch) as key. For mixed
 * signedness a plain `==` differs: int32_t(-1) == uint32_t(0xFFFFFFFF), but their keys are not equal.
 */
template <typename CharT1, typename CharT2>
struct needs_key_compare
    : std::integral_constant<bool, std::is_integral<CharT1>::value && std::is_integral<CharT2>::value &&
                                       (std::is_signed<CharT1>::value != std::is_signed<CharT2>::value)> {};

template <typename CharT1, typename CharT2>
inline auto char_equal(CharT1 a, CharT2 b)
    -> rapidfuzz::rf_enable_if_t<needs_key_compare<CharT1, CharT2>::value, bool>
{
    return static_cast<uint64_t>(a) == static_cast<uint64_t>(b);
}

template <typename CharT1, typename CharT2>
inline auto char_equal(CharT1 a, CharT2 b)
    -> rapidfuzz::rf_enable_if_t<!needs_key_compare<CharT1, CharT2>::value, bool>
{
    return a == b;
}

template <typename Iter>
using range_iterator_t = typename range_iterator<canonical_iterator_t<Iter>>::type;

template <typename CharT>
using normalized_char_t = iter_value_t<range_iterator_t<const CharT*>>;

template <typename Iter>
Range<range_iterator_t<Iter>> make_normalized_range(Iter first, Iter last)
{
    using Conv = range_iterator<canonical_iterator_t<Iter>>;
    return Range<range_iterator_t<Iter>>(Conv::apply(first), Conv::apply(last));
}

template <typename Iter>
auto make_range(Iter first, Iter last) -> Range<range_iterator_t<Iter>>
{
    return make_normalized_range(first, last);
}

#if defined(__cpp_lib_concepts) && defined(__cpp_concepts)
/* iterators into contiguous storage (e.g. of std::vector or std::string) are converted to pointers */
template <std::contiguous_iterator Iter>
    requires(!std::is_pointer_v<Iter>)
auto make_range(Iter first, Iter last)
{
    auto first_ptr = std::to_address(first);
    return make_normalized_range(first_ptr, first_ptr + (last - first));
}
#endif

template <typename T>
auto make_range(T& x) -> decltype(detail::make_range(to_begin(x), to_end(x)))
{
    return detail::make_range(to_begin(x), to_end(x));
}

template <typename InputIt1, typename InputIt2>
inline bool range_equal(const Range<InputIt1>& a, const Range<InputIt2>& b, std::false_type)
{
    return std::equal(a.begin(), a.end(), b.begin());
}

template <typename InputIt1, typename InputIt2>
inline bool range_equal(const Range<InputIt1>& a, const Range<InputIt2>& b, std::true_type)
{
    auto it2 = b.begin();
    for (auto it1 = a.begin(); it1 != a.end(); ++it1, ++it2)
        if (!char_equal(*it1, *it2)) return false;
    return true;
}

template <typename InputIt1, typename InputIt2>
inline bool operator==(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    if (a.size() != b.size()) return false;

    return range_equal(
        a, b,
        needs_key_compare<typename Range<InputIt1>::value_type, typename Range<InputIt2>::value_type>());
}

template <typename InputIt1, typename InputIt2>
inline bool operator!=(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    return !(a == b);
}

template <typename InputIt1, typename InputIt2>
inline bool operator<(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    return (std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end()));
}

template <typename InputIt1, typename InputIt2>
inline bool operator>(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    return b < a;
}

template <typename InputIt1, typename InputIt2>
inline bool operator<=(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    return !(b < a);
}

template <typename InputIt1, typename InputIt2>
inline bool operator>=(const Range<InputIt1>& a, const Range<InputIt2>& b)
{
    return !(a < b);
}

template <typename InputIt>
using RangeVec = std::vector<Range<InputIt>>;

} // namespace detail
} // namespace rapidfuzz
