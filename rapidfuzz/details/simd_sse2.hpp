/* SPDX-License-Identifier: MIT */
/* Copyright © 2022 Max Bachmann */
#pragma once

#include "rapidfuzz/details/intrinsics.hpp"
#include <array>
#include <bitset>
#include <emmintrin.h>
#include <limits>
#include <ostream>
#include <stdint.h>

namespace rapidfuzz {
namespace detail {
namespace simd_sse2 {

template <typename T>
class native_simd;

template <typename T>
native_simd<T> operator~(const native_simd<T>& a) noexcept;

template <>
class native_simd<uint64_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 2;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(uint64_t a) noexcept
    {
        xmm = _mm_set1_epi64x(static_cast<int64_t>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(uint64_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint64_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint64_t hmin() const noexcept
    {
        /* there is no 64 bit minimum before AVX512 */
        uint64_t arr[2];
        storeu(arr);
        return arr[1] < arr[0] ? arr[1] : arr[0];
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi64(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi64(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi64(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm_sub_epi64(_mm_setzero_si128(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm_sub_epi64(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        // no 64 compare instruction. Do two 32 bit compares
        __m128i com32 = _mm_cmpeq_epi32(xmm, b);         // 32 bit compares
        __m128i com32s = _mm_shuffle_epi32(com32, 0xB1); // swap low and high dwords
        __m128i test = _mm_and_si128(com32, com32s);     // low & high
        __m128i teste = _mm_srai_epi32(test, 31);        // extend sign bit to 32 bits
        __m128i testee = _mm_shuffle_epi32(teste, 0xF5); // extend sign bit to 64 bits
        return testee;
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return ~(b > *this);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        __m128i sign32 = _mm_set1_epi32(static_cast<int32_t>(0x80000000)); // sign bit of each dword
        __m128i aflip = _mm_xor_si128(xmm, sign32);        // a with sign bits flipped to use signed compare
        __m128i bflip = _mm_xor_si128(b, sign32);          // b with sign bits flipped to use signed compare
        __m128i equal = _mm_cmpeq_epi32(xmm, b);           // a == b, dwords
        __m128i bigger = _mm_cmpgt_epi32(aflip, bflip);    // a > b, dwords
        __m128i biggerl = _mm_shuffle_epi32(bigger, 0xA0); // a > b, low dwords copied to high dwords
        __m128i eqbig = _mm_and_si128(equal, biggerl);     // high part equal and low part bigger
        __m128i hibig =
            _mm_or_si128(bigger, eqbig); // high part bigger or high part equal and low part bigger
        __m128i big = _mm_shuffle_epi32(hibig, 0xF5); // result copied to low part
        return big;
    }
};

template <>
class native_simd<uint32_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 4;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(uint32_t a) noexcept
    {
        xmm = _mm_set1_epi32(static_cast<int>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(uint32_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint32_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint32_t hmin() const noexcept
    {
        /* there is no 32 bit minimum before SSE4.1 */
        uint32_t arr[4];
        storeu(arr);
        uint32_t res = arr[0];
        for (int i = 1; i < 4; ++i)
            res = arr[i] < res ? arr[i] : res;
        return res;
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi32(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi32(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi32(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm_sub_epi32(_mm_setzero_si128(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm_sub_epi32(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi32(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        /* sse4.1 */
#if 0
        return (Vec4ib)_mm_cmpeq_epi32(_mm_max_epu32(xmm, b), xmm); // a == max(a,b)
#endif

        return ~(b > *this);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        __m128i signbit = _mm_set1_epi32(static_cast<int32_t>(0x80000000));
        __m128i a1 = _mm_xor_si128(xmm, signbit);
        __m128i b1 = _mm_xor_si128(b, signbit);
        return _mm_cmpgt_epi32(a1, b1); // signed compare
    }
};

template <>
class native_simd<uint16_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 8;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(uint16_t a) noexcept
    {
        xmm = _mm_set1_epi16(static_cast<short>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(uint16_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint16_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint16_t hmin() const noexcept
    {
        /* SSE2 only has a signed 16 bit minimum, so flip the sign bit */
        const __m128i bias = _mm_set1_epi16(static_cast<short>(0x8000));
        __m128i x = _mm_xor_si128(xmm, bias);
        x = _mm_min_epi16(x, _mm_srli_si128(x, 8));
        x = _mm_min_epi16(x, _mm_srli_si128(x, 4));
        x = _mm_min_epi16(x, _mm_srli_si128(x, 2));
        return static_cast<uint16_t>(_mm_cvtsi128_si32(_mm_xor_si128(x, bias)) & 0xFFFF);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi16(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi16(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi16(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm_sub_epi16(_mm_setzero_si128(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm_sub_epi16(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi16(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        /* sse4.1 */
#if 0
        return _mm_cmpeq_epi16(_mm_max_epu16(xmm, b), xmm); // a == max(a,b)
#endif

        __m128i s = _mm_subs_epu16(b, xmm);             // b-a, saturated
        return _mm_cmpeq_epi16(s, _mm_setzero_si128()); // s == 0
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return ~(b >= *this);
    }
};

template <>
class native_simd<int16_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 8;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(int16_t a) noexcept : xmm(_mm_set1_epi16(a))
    {}

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(int16_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(int16_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    native_simd max(const native_simd& b) const noexcept
    {
        return _mm_max_epi16(xmm, b);
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        return _mm_or_si128(_mm_srli_si128(xmm, 2), _mm_slli_si128(carry, 14));
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi16(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi16(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi16(xmm, b);
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi16(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return ~(b > *this);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return _mm_cmpgt_epi16(xmm, b);
    }
};

template <>
class native_simd<int32_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 4;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(int32_t a) noexcept : xmm(_mm_set1_epi32(a))
    {}

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(int32_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(int32_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    native_simd max(const native_simd& b) const noexcept
    {
        /* pmaxsd is SSE4.1 */
        __m128i gt = _mm_cmpgt_epi32(xmm, b);
        return _mm_or_si128(_mm_and_si128(gt, xmm), _mm_andnot_si128(gt, b));
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        return _mm_or_si128(_mm_srli_si128(xmm, 4), _mm_slli_si128(carry, 12));
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi32(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi32(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi32(xmm, b);
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi32(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return ~(b > *this);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return _mm_cmpgt_epi32(xmm, b);
    }
};

template <>
class native_simd<uint8_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 16;
    __m128i xmm;

    native_simd() noexcept
    {}

    native_simd(__m128i val) noexcept : xmm(val)
    {}

    native_simd(uint8_t a) noexcept
    {
        xmm = _mm_set1_epi8(static_cast<char>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m128i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        return *this;
    }

    void store(uint8_t* p) const noexcept
    {
        _mm_store_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint8_t* p) const noexcept
    {
        _mm_storeu_si128(reinterpret_cast<__m128i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint8_t hmin() const noexcept
    {
        __m128i x = xmm;
        x = _mm_min_epu8(x, _mm_srli_si128(x, 8));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 4));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 2));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 1));
        return static_cast<uint8_t>(_mm_cvtsi128_si32(x) & 0xFF);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm_add_epi8(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm_add_epi8(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm_sub_epi8(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm_sub_epi8(_mm_setzero_si128(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm_sub_epi8(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi8(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return _mm_cmpeq_epi8(_mm_max_epu8(xmm, b), xmm); // a == max(a,b)
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return ~(b >= *this);
    }
};

template <typename T>
std::ostream& operator<<(std::ostream& os, const native_simd<T>& a)
{
    alignas(native_simd<T>::alignment) std::array<T, native_simd<T>::size> res;
    a.store(&res[0]);

    for (size_t i = res.size() - 1; i != 0; i--)
        os << std::bitset<std::numeric_limits<T>::digits>(res[i]) << "|";

    os << std::bitset<std::numeric_limits<T>::digits>(res[0]);
    return os;
}

template <typename T>
__m128i hadd_impl(__m128i x) noexcept;

template <>
inline __m128i hadd_impl<uint8_t>(__m128i x) noexcept
{
    return x;
}

template <>
inline __m128i hadd_impl<uint16_t>(__m128i x) noexcept
{
    const __m128i mask = _mm_set1_epi16(0x001f);
    __m128i y = _mm_srli_si128(x, 1);
    x = _mm_add_epi16(x, y);
    return _mm_and_si128(x, mask);
}

template <>
inline __m128i hadd_impl<uint32_t>(__m128i x) noexcept
{
    const __m128i mask = _mm_set1_epi32(0x0000003f);
    x = hadd_impl<uint16_t>(x);
    __m128i y = _mm_srli_si128(x, 2);
    x = _mm_add_epi32(x, y);
    return _mm_and_si128(x, mask);
}

template <>
inline __m128i hadd_impl<uint64_t>(__m128i x) noexcept
{
    return _mm_sad_epu8(x, _mm_setzero_si128());
}

template <typename T>
native_simd<T> popcount_impl(const native_simd<T>& v) noexcept
{
    const __m128i m1 = _mm_set1_epi8(0x55);
    const __m128i m2 = _mm_set1_epi8(0x33);
    const __m128i m3 = _mm_set1_epi8(0x0F);

    /* Note: if we returned x here it would be like _mm_popcnt_epi1(x) */
    __m128i y;
    __m128i x = v;
    /* add even and odd bits*/
    y = _mm_srli_epi64(x, 1); // put even bits in odd place
    y = _mm_and_si128(y, m1); // mask out the even bits (0x55)
    x = _mm_subs_epu8(x, y);  // shortcut to mask even bits and add
    /* if we just returned x here it would be like popcnt_epi2(x) */
    /* now add the half nibbles */
    y = _mm_srli_epi64(x, 2); // move half nibbles in place to add
    y = _mm_and_si128(y, m2); // mask off the extra half nibbles (0x0f)
    x = _mm_and_si128(x, m2); // ditto
    x = _mm_adds_epu8(x, y);  // totals are a maximum of 5 bits (0x1f)
    /* if we just returned x here it would be like popcnt_epi4(x) */
    /* now add the nibbles */
    y = _mm_srli_epi64(x, 4); // move nibbles in place to add
    x = _mm_adds_epu8(x, y);  // totals are a maximum of 6 bits (0x3f)
    x = _mm_and_si128(x, m3); // mask off the extra bits

    /* todo use when sse3 available
    __m128i lookup = _mm_setr_epi8(0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4);
    const __m128i low_mask = _mm_set1_epi8(0x0F);
    __m128i lo = _mm_and_si128(v, low_mask);
    __m128i hi = _mm_and_si256(_mm_srli_epi32(v, 4), low_mask);
    __m128i popcnt1 = _mm_shuffle_epi8(lookup, lo);
    __m128i popcnt2 = _mm_shuffle_epi8(lookup, hi);
    __m128i total = _mm_add_epi8(popcnt1, popcnt2);*/

    return hadd_impl<T>(x);
}

template <typename T>
std::array<T, native_simd<T>::size> popcount(const native_simd<T>& a) noexcept
{
    alignas(native_simd<T>::alignment) std::array<T, native_simd<T>::size> res;
    popcount_impl(a).store(&res[0]);
    return res;
}

// function andnot: a & ~ b
template <typename T>
native_simd<T> andnot(const native_simd<T>& a, const native_simd<T>& b)
{
    return _mm_andnot_si128(b, a);
}

template <typename T>
static inline native_simd<T> operator!=(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return ~(a == b);
}

static inline native_simd<uint8_t> operator<<(const native_simd<uint8_t>& a, int b) noexcept
{
    char mask = static_cast<char>(0xFF >> b);
    __m128i am = _mm_and_si128(a, _mm_set1_epi8(mask));
    return _mm_slli_epi16(am, b);
}

static inline native_simd<uint16_t> operator<<(const native_simd<uint16_t>& a, int b) noexcept
{
    return _mm_slli_epi16(a, b);
}

static inline native_simd<uint32_t> operator<<(const native_simd<uint32_t>& a, int b) noexcept
{
    return _mm_slli_epi32(a, b);
}

static inline native_simd<uint64_t> operator<<(const native_simd<uint64_t>& a, int b) noexcept
{
    return _mm_slli_epi64(a, b);
}

static inline native_simd<uint8_t> operator>>(const native_simd<uint8_t>& a, int b) noexcept
{
    char mask = static_cast<char>(0xFF << b);
    __m128i am = _mm_and_si128(a, _mm_set1_epi8(mask));
    return _mm_srli_epi16(am, b);
}

static inline native_simd<uint16_t> operator>>(const native_simd<uint16_t>& a, int b) noexcept
{
    return _mm_srli_epi16(a, b);
}

static inline native_simd<uint32_t> operator>>(const native_simd<uint32_t>& a, int b) noexcept
{
    return _mm_srli_epi32(a, b);
}

static inline native_simd<uint64_t> operator>>(const native_simd<uint64_t>& a, int b) noexcept
{
    return _mm_srli_epi64(a, b);
}

template <typename T>
native_simd<T> operator&(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm_and_si128(a, b);
}

template <typename T>
native_simd<T> operator&=(native_simd<T>& a, const native_simd<T>& b) noexcept
{
    a = a & b;
    return a;
}

template <typename T>
native_simd<T> operator|(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm_or_si128(a, b);
}

template <typename T>
native_simd<T> operator|=(native_simd<T>& a, const native_simd<T>& b) noexcept
{
    a = a | b;
    return a;
}

template <typename T>
native_simd<T> operator^(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm_xor_si128(a, b);
}

template <typename T>
native_simd<T> operator^=(native_simd<T>& a, const native_simd<T>& b) noexcept
{
    a = a ^ b;
    return a;
}

template <typename T>
native_simd<T> operator~(const native_simd<T>& a) noexcept
{
    return _mm_xor_si128(a, _mm_set1_epi32(-1));
}

template <typename T>
static inline native_simd<T> operator<=(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return b >= a;
}

template <typename T>
static inline native_simd<T> operator<(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return b > a;
}

/* Result of comparing two native_simd<uint8_t> as bitmask */
class lane_bits {
public:
    explicit lane_bits(const native_simd<uint8_t>& a) noexcept
    {
        bits = static_cast<uint16_t>(_mm_movemask_epi8(a));
    }

    lane_bits operator~() const noexcept
    {
        return lane_bits(static_cast<uint16_t>(~bits));
    }

    bool any() const noexcept
    {
        return bits != 0;
    }

    /* index of the first set lane, the mask must not be empty */
    size_t first_set() const noexcept
    {
        return countr_zero(bits);
    }

    /* index of the last set lane, the mask must not be empty */
    size_t last_set() const noexcept
    {
        return 31 - countl_zero(static_cast<uint32_t>(bits));
    }

private:
    explicit lane_bits(uint16_t b) noexcept : bits(b)
    {}

    uint16_t bits;
};

} // namespace simd_sse2
} // namespace detail
} // namespace rapidfuzz
