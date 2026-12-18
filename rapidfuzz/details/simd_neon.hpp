/* SPDX-License-Identifier: MIT */
#pragma once

#include "rapidfuzz/details/intrinsics.hpp"
#include <arm_neon.h>
#include <array>
#include <bitset>
#include <limits>
#include <ostream>
#include <stdint.h>

/* 128 bit NEON implementation for AArch64 (little endian).
 *
 * The interface mirrors simd_sse2.hpp. Every native_simd<T> stores its data as a
 * uint8x16_t, so each class only converts to and from a single register type
 * (like __m128i in the SSE2 version). Element-wise operations reinterpret the
 * register to the lane type they need, which compiles to no instructions. */

namespace rapidfuzz {
namespace detail {
namespace simd_neon {

template <typename T>
class native_simd;

template <>
class native_simd<uint64_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 2;
    uint8x16_t vec;

    native_simd() noexcept
    {}

    native_simd(uint8x16_t val) noexcept : vec(val)
    {}

    native_simd(uint64_t a) noexcept
    {
        vec = vreinterpretq_u8_u64(vdupq_n_u64(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator uint8x16_t() const noexcept
    {
        return vec;
    }

    native_simd load(const void* p) noexcept
    {
        /* p can point to an array of any integer type. Reading it as bytes is always allowed */
        vec = vld1q_u8(static_cast<const uint8_t*>(p));
        return *this;
    }

    void store(uint64_t* p) const noexcept
    {
        vst1q_u64(p, vreinterpretq_u64_u8(vec));
    }

    /* unaligned store */
    void storeu(uint64_t* p) const noexcept
    {
        vst1q_u64(p, vreinterpretq_u64_u8(vec));
    }

    /* minimum of all lanes */
    uint64_t hmin() const noexcept
    {
        const uint64x2_t v = vreinterpretq_u64_u8(vec);
        const uint64_t lo = vgetq_lane_u64(v, 0);
        const uint64_t hi = vgetq_lane_u64(v, 1);
        return hi < lo ? hi : lo;
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u64(vaddq_u64(vreinterpretq_u64_u8(vec), vreinterpretq_u64_u8(b.vec)));
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        *this = *this + b;
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u64(vsubq_u64(vreinterpretq_u64_u8(vec), vreinterpretq_u64_u8(b.vec)));
    }

    native_simd operator-() const noexcept
    {
        return vreinterpretq_u8_u64(vsubq_u64(vdupq_n_u64(0), vreinterpretq_u64_u8(vec)));
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        *this = *this - b;
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u64(vceqq_u64(vreinterpretq_u64_u8(vec), vreinterpretq_u64_u8(b.vec)));
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u64(vcgeq_u64(vreinterpretq_u64_u8(vec), vreinterpretq_u64_u8(b.vec)));
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u64(vcgtq_u64(vreinterpretq_u64_u8(vec), vreinterpretq_u64_u8(b.vec)));
    }
};

template <>
class native_simd<uint32_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 4;
    uint8x16_t vec;

    native_simd() noexcept
    {}

    native_simd(uint8x16_t val) noexcept : vec(val)
    {}

    native_simd(uint32_t a) noexcept
    {
        vec = vreinterpretq_u8_u32(vdupq_n_u32(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator uint8x16_t() const noexcept
    {
        return vec;
    }

    native_simd load(const void* p) noexcept
    {
        /* p can point to an array of any integer type. Reading it as bytes is always allowed */
        vec = vld1q_u8(static_cast<const uint8_t*>(p));
        return *this;
    }

    void store(uint32_t* p) const noexcept
    {
        vst1q_u32(p, vreinterpretq_u32_u8(vec));
    }

    /* unaligned store */
    void storeu(uint32_t* p) const noexcept
    {
        vst1q_u32(p, vreinterpretq_u32_u8(vec));
    }

    /* minimum of all lanes */
    uint32_t hmin() const noexcept
    {
        return vminvq_u32(vreinterpretq_u32_u8(vec));
    }

    native_simd max(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u32(vmaxq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        return vreinterpretq_u8_u32(vextq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(carry.vec), 1));
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u32(vaddq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        *this = *this + b;
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u32(vsubq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }

    native_simd operator-() const noexcept
    {
        return vreinterpretq_u8_u32(vsubq_u32(vdupq_n_u32(0), vreinterpretq_u32_u8(vec)));
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        *this = *this - b;
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u32(vceqq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u32(vcgeq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u32(vcgtq_u32(vreinterpretq_u32_u8(vec), vreinterpretq_u32_u8(b.vec)));
    }
};

template <>
class native_simd<uint16_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 8;
    uint8x16_t vec;

    native_simd() noexcept
    {}

    native_simd(uint8x16_t val) noexcept : vec(val)
    {}

    native_simd(uint16_t a) noexcept
    {
        vec = vreinterpretq_u8_u16(vdupq_n_u16(a));
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator uint8x16_t() const noexcept
    {
        return vec;
    }

    native_simd load(const void* p) noexcept
    {
        /* p can point to an array of any integer type. Reading it as bytes is always allowed */
        vec = vld1q_u8(static_cast<const uint8_t*>(p));
        return *this;
    }

    void store(uint16_t* p) const noexcept
    {
        vst1q_u16(p, vreinterpretq_u16_u8(vec));
    }

    /* unaligned store */
    void storeu(uint16_t* p) const noexcept
    {
        vst1q_u16(p, vreinterpretq_u16_u8(vec));
    }

    /* minimum of all lanes */
    uint16_t hmin() const noexcept
    {
        return vminvq_u16(vreinterpretq_u16_u8(vec));
    }

    native_simd max(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u16(vmaxq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }

    /* Moves every lane down by one position: result[i] = a[i + 1], and the last lane is the first lane of
     * carry. Chaining it through several vectors shifts a longer array by one element. */
    native_simd shift_down(const native_simd& carry) const noexcept
    {
        return vreinterpretq_u8_u16(vextq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(carry.vec), 1));
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u16(vaddq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        *this = *this + b;
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return vreinterpretq_u8_u16(vsubq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }

    native_simd operator-() const noexcept
    {
        return vreinterpretq_u8_u16(vsubq_u16(vdupq_n_u16(0), vreinterpretq_u16_u8(vec)));
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        *this = *this - b;
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u16(vceqq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u16(vcgeq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return vreinterpretq_u8_u16(vcgtq_u16(vreinterpretq_u16_u8(vec), vreinterpretq_u16_u8(b.vec)));
    }
};

template <>
class native_simd<uint8_t> {
public:
    static constexpr int alignment = 16;
    static const int size = 16;
    uint8x16_t vec;

    native_simd() noexcept
    {}

    native_simd(uint8x16_t val) noexcept : vec(val)
    {}

    native_simd(uint8_t a) noexcept
    {
        vec = vdupq_n_u8(a);
    }

    native_simd(const void* p) noexcept
    {
        load(p);
    }

    operator uint8x16_t() const noexcept
    {
        return vec;
    }

    native_simd load(const void* p) noexcept
    {
        /* p can point to an array of any integer type. Reading it as bytes is always allowed */
        vec = vld1q_u8(static_cast<const uint8_t*>(p));
        return *this;
    }

    void store(uint8_t* p) const noexcept
    {
        vst1q_u8(p, vec);
    }

    /* unaligned store */
    void storeu(uint8_t* p) const noexcept
    {
        vst1q_u8(p, vec);
    }

    /* minimum of all lanes */
    uint8_t hmin() const noexcept
    {
        return vminvq_u8(vec);
    }

    native_simd operator+(const native_simd b) const noexcept
    {
        return vaddq_u8(vec, b.vec);
    }

    native_simd& operator+=(const native_simd b) noexcept
    {
        *this = *this + b;
        return *this;
    }

    native_simd operator-(const native_simd b) const noexcept
    {
        return vsubq_u8(vec, b.vec);
    }

    native_simd operator-() const noexcept
    {
        return vsubq_u8(vdupq_n_u8(0), vec);
    }

    native_simd& operator-=(const native_simd b) noexcept
    {
        *this = *this - b;
        return *this;
    }

    native_simd operator==(const native_simd& b) const noexcept
    {
        return vceqq_u8(vec, b.vec);
    }

    native_simd operator>=(const native_simd& b) const noexcept
    {
        return vcgeq_u8(vec, b.vec);
    }

    native_simd operator>(const native_simd& b) const noexcept
    {
        return vcgtq_u8(vec, b.vec);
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

/* vcntq_u8 counts the bits of every byte. The byte counts are then widened to the lane
 * size by pairwise adding neighbouring lanes (vpaddlq), which can not overflow */
template <typename T>
uint8x16_t hadd_impl(uint8x16_t x) noexcept;

template <>
inline uint8x16_t hadd_impl<uint8_t>(uint8x16_t x) noexcept
{
    return x;
}

template <>
inline uint8x16_t hadd_impl<uint16_t>(uint8x16_t x) noexcept
{
    return vreinterpretq_u8_u16(vpaddlq_u8(x));
}

template <>
inline uint8x16_t hadd_impl<uint32_t>(uint8x16_t x) noexcept
{
    return vreinterpretq_u8_u32(vpaddlq_u16(vpaddlq_u8(x)));
}

template <>
inline uint8x16_t hadd_impl<uint64_t>(uint8x16_t x) noexcept
{
    return vreinterpretq_u8_u64(vpaddlq_u32(vpaddlq_u16(vpaddlq_u8(x))));
}

template <typename T>
native_simd<T> popcount_impl(const native_simd<T>& v) noexcept
{
    return hadd_impl<T>(vcntq_u8(v));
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
    return vbicq_u8(a, b);
}

template <typename T>
static inline native_simd<T> operator!=(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return ~(a == b);
}

/* vshlq_* shifts by a signed per lane count held in a register, so the shift width does
 * not have to be a compile time constant. A negative count shifts to the right. Counts
 * of the lane width or more give 0, just like the SSE2 shifts */
static inline native_simd<uint8_t> operator<<(const native_simd<uint8_t>& a, int b) noexcept
{
    return vshlq_u8(a, vdupq_n_s8(static_cast<int8_t>(b)));
}

static inline native_simd<uint16_t> operator<<(const native_simd<uint16_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u16(vshlq_u16(vreinterpretq_u16_u8(a), vdupq_n_s16(static_cast<int16_t>(b))));
}

static inline native_simd<uint32_t> operator<<(const native_simd<uint32_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u32(vshlq_u32(vreinterpretq_u32_u8(a), vdupq_n_s32(b)));
}

static inline native_simd<uint64_t> operator<<(const native_simd<uint64_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u64(vshlq_u64(vreinterpretq_u64_u8(a), vdupq_n_s64(b)));
}

static inline native_simd<uint8_t> operator>>(const native_simd<uint8_t>& a, int b) noexcept
{
    return vshlq_u8(a, vdupq_n_s8(static_cast<int8_t>(-b)));
}

static inline native_simd<uint16_t> operator>>(const native_simd<uint16_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u16(vshlq_u16(vreinterpretq_u16_u8(a), vdupq_n_s16(static_cast<int16_t>(-b))));
}

static inline native_simd<uint32_t> operator>>(const native_simd<uint32_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u32(vshlq_u32(vreinterpretq_u32_u8(a), vdupq_n_s32(-b)));
}

static inline native_simd<uint64_t> operator>>(const native_simd<uint64_t>& a, int b) noexcept
{
    return vreinterpretq_u8_u64(vshlq_u64(vreinterpretq_u64_u8(a), vdupq_n_s64(-b)));
}

template <typename T>
native_simd<T> operator&(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return vandq_u8(a, b);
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
    return vorrq_u8(a, b);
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
    return veorq_u8(a, b);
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
    return vmvnq_u8(a);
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

/* The maximum of every byte. Like the AVX2 version it is only used on values below 256, where it gives the
 * maximum of every lane */
template <typename T>
static inline native_simd<T> max8(const native_simd<T>& a, const native_simd<T>& b) noexcept
{
    return vmaxq_u8(a, b);
}

/* Shift every lane left by the count in the same lane. NEON does this natively for every lane size, so
 * unlike AVX2 no emulation is needed for 8 and 16 bit lanes. The shift uses the lowest byte of each count,
 * so counts must be below 128; counts of the lane width or more give 0 */
static inline native_simd<uint8_t> sllv(const native_simd<uint8_t>& a,
                                        const native_simd<uint8_t>& count) noexcept
{
    return vshlq_u8(a, vreinterpretq_s8_u8(count));
}

static inline native_simd<uint16_t> sllv(const native_simd<uint16_t>& a,
                                         const native_simd<uint16_t>& count) noexcept
{
    return vreinterpretq_u8_u16(vshlq_u16(vreinterpretq_u16_u8(a), vreinterpretq_s16_u8(count)));
}

static inline native_simd<uint32_t> sllv(const native_simd<uint32_t>& a,
                                         const native_simd<uint32_t>& count) noexcept
{
    return vreinterpretq_u8_u32(vshlq_u32(vreinterpretq_u32_u8(a), vreinterpretq_s32_u8(count)));
}

static inline native_simd<uint64_t> sllv(const native_simd<uint64_t>& a,
                                         const native_simd<uint64_t>& count) noexcept
{
    return vreinterpretq_u8_u64(vshlq_u64(vreinterpretq_u64_u8(a), vreinterpretq_s64_u8(count)));
}

/* Result of comparing two native_simd<uint8_t> as bitmask */
class lane_bits {
public:
    explicit lane_bits(const native_simd<uint8_t>& a) noexcept
    {
        /* narrowing shift keeps a nibble per lane of a comparison result */
        bits = vget_lane_u64(vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(a.vec), 4)), 0);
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
        return countr_zero(bits) >> 2;
    }

    /* index of the last set lane, the mask must not be empty */
    size_t last_set() const noexcept
    {
        return (63 - countl_zero(bits)) >> 2;
    }

private:
    explicit lane_bits(uint64_t b) noexcept : bits(b)
    {}

    uint64_t bits;
};

} // namespace simd_neon
} // namespace detail
} // namespace rapidfuzz
