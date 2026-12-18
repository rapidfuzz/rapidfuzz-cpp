/* SPDX-License-Identifier: MIT */
/* Copyright © 2022 Max Bachmann */
#pragma once

#include "rapidfuzz/details/intrinsics.hpp"
#include <array>
#include <bitset>
#include <immintrin.h>
#include <limits>
#include <ostream>
#include <stdint.h>

namespace rapidfuzz {
namespace detail {
namespace simd_avx2 {

template <typename T>
class native_simd;

template <typename T>
native_simd<T> operator~(const native_simd<T>& a) noexcept;

template <>
class native_simd<uint64_t> {
public:
    using value_type = uint64_t;

    static constexpr int alignment = 32;
    static const int size = 4;
    __m256i xmm;

    native_simd() noexcept
    {}

    native_simd(__m256i val) noexcept : xmm(val)
    {}

    native_simd(uint64_t a) noexcept
    {
        xmm = _mm256_set1_epi64x(static_cast<int64_t>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m256i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(p));
        return *this;
    }

    void store(uint64_t* p) const noexcept
    {
        _mm256_store_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint64_t* p) const noexcept
    {
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint64_t hmin() const noexcept
    {
        /* there is no 64 bit minimum before AVX512 */
        uint64_t arr[4];
        storeu(arr);
        uint64_t res = arr[0];
        for (int i = 1; i < 4; ++i)
            res = arr[i] < res ? arr[i] : res;
        return res;
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm256_add_epi64(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm256_add_epi64(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm256_sub_epi64(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm256_sub_epi64(_mm256_setzero_si256(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm256_sub_epi64(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi64(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return ~(b > *this);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        __m256i sign64 = native_simd<uint64_t>(0x8000000000000000);
        __m256i aflip = _mm256_xor_si256(xmm, sign64);
        __m256i bflip = _mm256_xor_si256(b, sign64);
        return _mm256_cmpgt_epi64(aflip, bflip); // signed compare
    }
};

template <>
class native_simd<uint32_t> {
public:
    using value_type = uint32_t;

    static constexpr int alignment = 32;
    static const int size = 8;
    __m256i xmm;

    native_simd() noexcept
    {}

    native_simd(__m256i val) noexcept : xmm(val)
    {}

    native_simd(uint32_t a) noexcept
    {
        xmm = _mm256_set1_epi32(static_cast<int>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m256i() const
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(p));
        return *this;
    }

    void store(uint32_t* p) const noexcept
    {
        _mm256_store_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint32_t* p) const noexcept
    {
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint32_t hmin() const noexcept
    {
        __m128i x = _mm_min_epu32(_mm256_castsi256_si128(xmm), _mm256_extracti128_si256(xmm, 1));
        x = _mm_min_epu32(x, _mm_srli_si128(x, 8));
        x = _mm_min_epu32(x, _mm_srli_si128(x, 4));
        return static_cast<uint32_t>(_mm_cvtsi128_si32(x));
    }

    native_simd max(const native_simd& b) const noexcept
    {
        return _mm256_max_epu32(xmm, b);
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        __m256i t = _mm256_permute2x128_si256(xmm, carry, 0x21);
        return _mm256_alignr_epi8(t, xmm, 4);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm256_add_epi32(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm256_add_epi32(xmm, b);
        return *this;
    }

    native_simd operator-() const noexcept
    {
        return _mm256_sub_epi32(_mm256_setzero_si256(), xmm);
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm256_sub_epi32(xmm, b);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm256_sub_epi32(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi32(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi32(_mm256_max_epu32(xmm, b), xmm); // a == max(a,b)
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        __m256i signbit = _mm256_set1_epi32(static_cast<int32_t>(0x80000000));
        __m256i a1 = _mm256_xor_si256(xmm, signbit);
        __m256i b1 = _mm256_xor_si256(b, signbit);
        return _mm256_cmpgt_epi32(a1, b1); // signed compare
    }
};

template <>
class native_simd<uint16_t> {
public:
    using value_type = uint16_t;

    static constexpr int alignment = 32;
    static const int size = 16;
    __m256i xmm;

    native_simd() noexcept
    {}

    native_simd(__m256i val) : xmm(val)
    {}

    native_simd(uint16_t a) noexcept
    {
        xmm = _mm256_set1_epi16(static_cast<short>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m256i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(p));
        return *this;
    }

    void store(uint16_t* p) const noexcept
    {
        _mm256_store_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint16_t* p) const noexcept
    {
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint16_t hmin() const noexcept
    {
        __m128i x = _mm_min_epu16(_mm256_castsi256_si128(xmm), _mm256_extracti128_si256(xmm, 1));
        return static_cast<uint16_t>(_mm_cvtsi128_si32(_mm_minpos_epu16(x)) & 0xFFFF);
    }

    native_simd max(const native_simd& b) const noexcept
    {
        return _mm256_max_epu16(xmm, b);
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        __m256i t = _mm256_permute2x128_si256(xmm, carry, 0x21); // [a.high, carry.low]
        return _mm256_alignr_epi8(t, xmm, 2);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm256_add_epi16(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm256_add_epi16(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm256_sub_epi16(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm256_sub_epi16(_mm256_setzero_si256(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm256_sub_epi16(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi16(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi16(_mm256_max_epu16(xmm, b), xmm); // a == max(a,b)
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return ~(b >= *this);
    }
};

template <>
class native_simd<uint8_t> {
public:
    using value_type = uint8_t;

    static constexpr int alignment = 32;
    static const int size = 32;
    __m256i xmm;

    native_simd() noexcept
    {}

    native_simd(__m256i val) noexcept : xmm(val)
    {}

    native_simd(uint8_t a) noexcept
    {
        xmm = _mm256_set1_epi8(static_cast<char>(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator __m256i() const noexcept
    {
        return xmm;
    }

    native_simd load(const void* p) noexcept
    {
        xmm = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(p));
        return *this;
    }

    void store(uint8_t* p) const noexcept
    {
        _mm256_store_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* unaligned store */
    void storeu(uint8_t* p) const noexcept
    {
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(p), xmm);
    }

    /* minimum of all lanes */
    uint8_t hmin() const noexcept
    {
        __m128i x = _mm_min_epu8(_mm256_castsi256_si128(xmm), _mm256_extracti128_si256(xmm, 1));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 8));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 4));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 2));
        x = _mm_min_epu8(x, _mm_srli_si128(x, 1));
        return static_cast<uint8_t>(_mm_cvtsi128_si32(x) & 0xFF);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return _mm256_add_epi8(xmm, b);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        xmm = _mm256_add_epi8(xmm, b);
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return _mm256_sub_epi8(xmm, b);
    }

    native_simd operator-() const noexcept
    {
        return _mm256_sub_epi8(_mm256_setzero_si256(), xmm);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        xmm = _mm256_sub_epi8(xmm, b);
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi8(xmm, b);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return _mm256_cmpeq_epi8(_mm256_max_epu8(xmm, b), xmm); // a == max(a,b)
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
__m256i hadd_impl(__m256i x) noexcept;

template <>
inline __m256i hadd_impl<uint8_t>(__m256i x) noexcept
{
    return x;
}

template <>
inline __m256i hadd_impl<uint16_t>(__m256i x) noexcept
{
    const __m256i mask = _mm256_set1_epi16(0x001f);
    __m256i y = _mm256_srli_si256(x, 1);
    x = _mm256_add_epi16(x, y);
    return _mm256_and_si256(x, mask);
}

template <>
inline __m256i hadd_impl<uint32_t>(__m256i x) noexcept
{
    const __m256i mask = _mm256_set1_epi32(0x0000003F);
    x = hadd_impl<uint16_t>(x);
    __m256i y = _mm256_srli_si256(x, 2);
    x = _mm256_add_epi32(x, y);
    return _mm256_and_si256(x, mask);
}

template <>
inline __m256i hadd_impl<uint64_t>(__m256i x) noexcept
{
    return _mm256_sad_epu8(x, _mm256_setzero_si256());
}

/* based on the paper `Faster Population Counts Using AVX2 Instructions` */
template <typename T>
native_simd<T> popcount_impl(const native_simd<T>& v) noexcept
{
    __m256i lookup = _mm256_setr_epi8(0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 0, 1, 1, 2, 1, 2, 2, 3,
                                      1, 2, 2, 3, 2, 3, 3, 4);
    const __m256i low_mask = _mm256_set1_epi8(0x0F);
    __m256i lo = _mm256_and_si256(v, low_mask);
    __m256i hi = _mm256_and_si256(_mm256_srli_epi32(v, 4), low_mask);
    __m256i popcnt1 = _mm256_shuffle_epi8(lookup, lo);
    __m256i popcnt2 = _mm256_shuffle_epi8(lookup, hi);
    __m256i total = _mm256_add_epi8(popcnt1, popcnt2);
    return hadd_impl<T>(total);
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
    return _mm256_andnot_si256(b, a);
}

template <typename T>
static inline native_simd<T> operator!=(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return ~(a == b);
}

static inline native_simd<uint8_t> operator<<(const native_simd<uint8_t>& a, int b) noexcept
{
    char mask = static_cast<char>(0xFF >> b);
    __m256i am = _mm256_and_si256(a, _mm256_set1_epi8(mask));
    return _mm256_slli_epi16(am, b);
}

static inline native_simd<uint16_t> operator<<(const native_simd<uint16_t>& a, int b) noexcept
{
    return _mm256_slli_epi16(a, b);
}

static inline native_simd<uint32_t> operator<<(const native_simd<uint32_t>& a, int b) noexcept
{
    return _mm256_slli_epi32(a, b);
}

static inline native_simd<uint64_t> operator<<(const native_simd<uint64_t>& a, int b) noexcept
{
    return _mm256_slli_epi64(a, b);
}

static inline native_simd<uint8_t> operator>>(const native_simd<uint8_t>& a, int b) noexcept
{
    char mask = static_cast<char>(0xFF << b);
    __m256i am = _mm256_and_si256(a, _mm256_set1_epi8(mask));
    return _mm256_srli_epi16(am, b);
}

static inline native_simd<uint16_t> operator>>(const native_simd<uint16_t>& a, int b) noexcept
{
    return _mm256_srli_epi16(a, b);
}

static inline native_simd<uint32_t> operator>>(const native_simd<uint32_t>& a, int b) noexcept
{
    return _mm256_srli_epi32(a, b);
}

static inline native_simd<uint64_t> operator>>(const native_simd<uint64_t>& a, int b) noexcept
{
    return _mm256_srli_epi64(a, b);
}

template <typename T>
native_simd<T> operator&(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm256_and_si256(a, b);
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
    return _mm256_or_si256(a, b);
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
    return _mm256_xor_si256(a, b);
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
    return _mm256_xor_si256(a, _mm256_set1_epi32(-1));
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

template <typename T>
static inline native_simd<T> max8(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm256_max_epu8(a, b);
}

template <typename T>
static inline native_simd<T> min8(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm256_min_epu8(a, b);
}

template <typename T>
static inline native_simd<T> min16(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm256_min_epu16(a, b);
}

template <typename T>
static inline native_simd<T> min32(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return _mm256_min_epu32(a, b);
}

/* taken from https://stackoverflow.com/a/51807800 */
static inline native_simd<uint8_t> sllv(const native_simd<uint8_t>& a,
                                        const native_simd<uint8_t>& count_) noexcept
{
    __m256i mask_hi = _mm256_set1_epi32(static_cast<int32_t>(0xFF00FF00));
    __m256i multiplier_lut = _mm256_set_epi8(0, 0, 0, 0, 0, 0, 0, 0, char(-128), 64, 32, 16, 8, 4, 2, 1, 0, 0,
                                             0, 0, 0, 0, 0, 0, char(-128), 64, 32, 16, 8, 4, 2, 1);

    __m256i count_sat =
        _mm256_min_epu8(count_, _mm256_set1_epi8(8)); /* AVX shift counts are not masked. So a_i << n_i = 0
                                                         for n_i >= 8. count_sat is always less than 9.*/
    __m256i multiplier = _mm256_shuffle_epi8(
        multiplier_lut, count_sat); /* Select the right multiplication factor in the lookup table. */
    __m256i x_lo = _mm256_mullo_epi16(a, multiplier); /* Unfortunately _mm256_mullo_epi8 doesn't exist. Split
                                                         the 16 bit elements in a high and low part. */

    __m256i multiplier_hi = _mm256_srli_epi16(multiplier, 8); /* The multiplier of the high bits. */
    __m256i a_hi = _mm256_and_si256(a, mask_hi);              /* Mask off the low bits.              */
    __m256i x_hi = _mm256_mullo_epi16(a_hi, multiplier_hi);
    __m256i x = _mm256_blendv_epi8(x_lo, x_hi, mask_hi); /* Merge the high and low part. */
    return x;
}

/* taken from https://stackoverflow.com/a/51805592 */
static inline native_simd<uint16_t> sllv(const native_simd<uint16_t>& a,
                                         const native_simd<uint16_t>& count) noexcept
{
    const __m256i mask = _mm256_set1_epi32(static_cast<int32_t>(0xFFFF0000));
    __m256i low_half = _mm256_sllv_epi32(a, _mm256_andnot_si256(mask, count));
    __m256i high_half = _mm256_sllv_epi32(_mm256_and_si256(mask, a), _mm256_srli_epi32(count, 16));
    return _mm256_blend_epi16(low_half, high_half, 0xAA);
}

static inline native_simd<uint32_t> sllv(const native_simd<uint32_t>& a,
                                         const native_simd<uint32_t>& count) noexcept
{
    return _mm256_sllv_epi32(a, count);
}

static inline native_simd<uint64_t> sllv(const native_simd<uint64_t>& a,
                                         const native_simd<uint64_t>& count) noexcept
{
    return _mm256_sllv_epi64(a, count);
}

/* Result of comparing two native_simd<uint8_t> as bitmask */
class lane_bits {
public:
    explicit lane_bits(const native_simd<uint8_t>& a) noexcept
    {
        bits = static_cast<uint32_t>(_mm256_movemask_epi8(a));
    }

    lane_bits operator~() const noexcept
    {
        return lane_bits(~bits);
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
        return 31 - countl_zero(bits);
    }

private:
    explicit lane_bits(uint32_t b) noexcept : bits(b)
    {}

    uint32_t bits;
};

} // namespace simd_avx2
} // namespace detail
} // namespace rapidfuzz
