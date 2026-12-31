/* SPDX-License-Identifier: MIT */
/* Copyright © 2021 Max Bachmann */

#pragma once

#include "rapidfuzz/details/config.hpp"
#include <bitset>
#include <cassert>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <stdint.h>
#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
#    include <intrin.h>
#endif

#if defined(__has_builtin)
#    if __has_builtin(__builtin_addcll)
#        define RAPIDFUZZ_HAS_BUILTIN_ADDCLL 1
#    endif
#endif

#if !defined(RAPIDFUZZ_HAS_BUILTIN_ADDCLL) && (defined(__x86_64__) || defined(_M_X64))
#    if !defined(_MSC_VER) || defined(__clang__)
#        include <immintrin.h>
#    endif
#    define RAPIDFUZZ_HAS_ADDCARRY_U64 1
#endif

namespace rapidfuzz {
namespace detail {

template <typename T>
T bit_mask_lsb(size_t n)
{
    T mask = static_cast<T>(-1);
    if (n < sizeof(T) * 8) {
        mask += static_cast<T>(static_cast<T>(1) << n);
    }
    return mask;
}

template <typename T>
bool bittest(T a, int bit)
{
    return (a >> bit) & 1;
}

/*
 * shift right without undefined behavior for shifts > bit width
 */
template <typename U>
constexpr uint64_t shr64(uint64_t a, U shift)
{
    return (shift < 64) ? a >> shift : 0;
}

/*
 * shift left without undefined behavior for shifts > bit width
 */
template <typename U>
constexpr uint64_t shl64(uint64_t a, U shift)
{
    return (shift < 64) ? a << shift : 0;
}

inline uint64_t addc64(uint64_t a, uint64_t b, uint64_t carryin, uint64_t* carryout)
{
#if defined(RAPIDFUZZ_HAS_BUILTIN_ADDCLL)
    unsigned long long carry;
    unsigned long long res = __builtin_addcll(a, b, carryin, &carry);
    *carryout = carry;
    return res;
#elif defined(RAPIDFUZZ_HAS_ADDCARRY_U64)
    unsigned long long res;
    *carryout = _addcarry_u64(static_cast<unsigned char>(carryin), a, b, &res);
    return res;
#else
    // this isn't detected as add carry chain by many compilers
    a += carryin;
    *carryout = a < carryin;
    a += b;
    *carryout |= a < b;
    return a;
#endif
}

static inline size_t checked_add(size_t a, size_t b)
{
    if (a > std::numeric_limits<size_t>::max() - b) throw std::overflow_error("size_t overflow");
    return a + b;
}

static inline size_t checked_mul(size_t a, size_t b)
{
    if (b != 0 && a > std::numeric_limits<size_t>::max() / b) throw std::overflow_error("size_t overflow");
    return a * b;
}

template <typename... Rest>
size_t checked_add(size_t a, size_t b, size_t c, Rest... rest)
{
    return checked_add(checked_add(a, b), c, static_cast<size_t>(rest)...);
}

template <typename... Rest>
size_t checked_mul(size_t a, size_t b, size_t c, Rest... rest)
{
    return checked_mul(checked_mul(a, b), c, static_cast<size_t>(rest)...);
}

static inline size_t saturating_mul(size_t a, size_t b)
{
    if (b != 0 && a > std::numeric_limits<size_t>::max() / b) return std::numeric_limits<size_t>::max();
    return a * b;
}

template <typename... Rest>
size_t saturating_mul(size_t a, size_t b, size_t c, Rest... rest)
{
    return saturating_mul(saturating_mul(a, b), c, static_cast<size_t>(rest)...);
}

template <typename T, typename U>
constexpr T ceil_div(T a, U divisor)
{
    return a / static_cast<T>(divisor) + static_cast<T>(a % static_cast<T>(divisor) != 0);
}

static inline size_t popcount(uint64_t x)
{
    return std::bitset<64>(x).count();
}

static inline size_t popcount(uint32_t x)
{
    return std::bitset<32>(x).count();
}

static inline size_t popcount(uint16_t x)
{
    return std::bitset<16>(x).count();
}

static inline size_t popcount(uint8_t x)
{
    static constexpr uint8_t bit_count[256] = {
        0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
        1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5, 2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
        1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5, 2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
        2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
        1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5, 2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
        2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
        2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
        3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7, 4, 5, 5, 6, 5, 6, 6, 7, 5, 6, 6, 7, 6, 7, 7, 8};
    return bit_count[x];
}

template <typename T>
RAPIDFUZZ_CONSTEXPR_CXX14 T rotl(T x, unsigned int n)
{
    unsigned int num_bits = std::numeric_limits<T>::digits;
    assert(n < num_bits);
    unsigned int count_mask = num_bits - 1;

#if _MSC_VER && !defined(__clang__)
#    pragma warning(push)
/* unary minus operator applied to unsigned type, result still unsigned */
#    pragma warning(disable : 4146)
#endif
    return (x << n) | (x >> (-n & count_mask));
#if _MSC_VER && !defined(__clang__)
#    pragma warning(pop)
#endif
}

/**
 * Extract the lowest set bit from a. If no bits are set in a returns 0.
 */
template <typename T>
constexpr T blsi(T a)
{
#if _MSC_VER && !defined(__clang__)
#    pragma warning(push)
/* unary minus operator applied to unsigned type, result still unsigned */
#    pragma warning(disable : 4146)
#endif
    return a & -a;
#if _MSC_VER && !defined(__clang__)
#    pragma warning(pop)
#endif
}

/**
 * Clear the lowest set bit in a.
 */
template <typename T>
constexpr T blsr(T x)
{
    return x & (x - 1);
}

/**
 * Sets all the lower bits of the result to 1 up to and including lowest set bit (=1) in a.
 * If a is zero, blsmsk sets all bits to 1.
 */
template <typename T>
constexpr T blsmsk(T a)
{
    return a ^ (a - 1);
}

#if defined(_MSC_VER) && !defined(__clang__)
static inline unsigned int countr_zero(uint32_t x)
{
    unsigned long trailing_zero = 0;
    _BitScanForward(&trailing_zero, x);
    return trailing_zero;
}

#    if defined(_M_ARM) || defined(_M_X64)
static inline unsigned int countr_zero(uint64_t x)
{
    unsigned long trailing_zero = 0;
    _BitScanForward64(&trailing_zero, x);
    return trailing_zero;
}
#    else
static inline unsigned int countr_zero(uint64_t x)
{
    uint32_t msh = (uint32_t)(x >> 32);
    uint32_t lsh = (uint32_t)(x & 0xFFFFFFFF);
    if (lsh != 0) return countr_zero(lsh);
    return 32 + countr_zero(msh);
}
#    endif

#else /*  gcc / clang */
static inline unsigned int countr_zero(uint32_t x)
{
    return static_cast<unsigned int>(__builtin_ctz(x));
}

static inline unsigned int countr_zero(uint64_t x)
{
    return static_cast<unsigned int>(__builtin_ctzll(x));
}
#endif

static inline unsigned int countr_zero(uint16_t x)
{
    return countr_zero(static_cast<uint32_t>(x));
}

static inline unsigned int countr_zero(uint8_t x)
{
    return countr_zero(static_cast<uint32_t>(x));
}

#if defined(_MSC_VER) && !defined(__clang__)
static inline unsigned int countl_zero(uint32_t x)
{
    unsigned long index = 0;
    _BitScanReverse(&index, x);
    return 31 - index;
}

#    if defined(_M_ARM) || defined(_M_X64)
static inline unsigned int countl_zero(uint64_t x)
{
    unsigned long index = 0;
    _BitScanReverse64(&index, x);
    return 63 - index;
}
#    else
static inline unsigned int countl_zero(uint64_t x)
{
    uint32_t msh = (uint32_t)(x >> 32);
    uint32_t lsh = (uint32_t)(x & 0xFFFFFFFF);
    if (msh != 0) return countl_zero(msh);
    return 32 + countl_zero(lsh);
}
#    endif
#else /*  gcc / clang */
static inline unsigned int countl_zero(uint32_t x)
{
    return static_cast<unsigned int>(__builtin_clz(x));
}

static inline unsigned int countl_zero(uint64_t x)
{
    return static_cast<unsigned int>(__builtin_clzll(x));
}
#endif

template <typename T, T N, T Pos = 0, bool IsEmpty = (N == 0)>
struct UnrollImpl;

template <typename T, T N, T Pos>
struct UnrollImpl<T, N, Pos, false> {
    template <typename F>
    static RAPIDFUZZ_FORCE_INLINE void call(F&& f)
    {
        RAPIDFUZZ_FORCE_INLINE_CALLS f(Pos);
        UnrollImpl<T, N - 1, Pos + 1>::call(std::forward<F>(f));
    }
};

template <typename T, T N, T Pos>
struct UnrollImpl<T, N, Pos, true> {
    template <typename F>
    static void call(F&&)
    {}
};

template <typename T, T N, class F>
RAPIDFUZZ_CONSTEXPR_CXX14 RAPIDFUZZ_FORCE_INLINE void unroll(F&& f)
{
    UnrollImpl<T, N>::call(f);
}

} // namespace detail
} // namespace rapidfuzz
