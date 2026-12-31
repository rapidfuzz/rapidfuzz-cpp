/* SPDX-License-Identifier: MIT */
/* Copyright © 2021-present Max Bachmann */
#pragma once

/*
 * Semi-local LCS (seaweed combing, Tiskin 2008, "Semi-local string comparison: algorithmic
 * techniques and applications", Algorithm 5.1) of s1 against every prefix, window of length
 * len1 and suffix of s2. Requires len1 <= len2. Runs in O(len1 * len2) time and
 * O(len1 + len2) memory, independent of any score cutoff.
 *
 * Seaweeds are strands that travel through the LCS alignment grid (rows = s1, columns = s2).
 * Strand ids 0..len1-1 enter from the left, ids len1..len1+len2-1 enter from the top.
 * After combing, lcs(s1, s2[i:j]) = (j - i) - #{strands that enter from the top in columns
 * [i, j) and leave at the bottom in columns [i, j)}. Sliding this count over s2 takes O(1)
 * per step.
 *
 * Layout of this file:
 *   1. SeaweedTraits          what differs between the SIMD backends and the scalar fallback
 *   2. seaweed_comb_*         the combing, in three variants (scalar, SIMD diagonals, SIMD registers)
 *   3. seaweed_comb           picks the variant
 *   4. SeaweedWorkspace,      the memory of one call and the input of the comb
 *      seaweed_char_ids
 *   5. SeaweedLcs             combs and turns the strands into LCS tables
 */

#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/config.hpp"
#include "rapidfuzz/details/intrinsics.hpp"
#include "rapidfuzz/details/simd.hpp"
#include "rapidfuzz/details/type_traits.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

namespace rapidfuzz {
namespace detail {

/* ------------------------------------------------------------------------------------------------------
 * 1. Backend traits
 * ------------------------------------------------------------------------------------------------------ */

#ifdef RAPIDFUZZ_SIMD
#    ifdef RAPIDFUZZ_AVX2
namespace seaweed_simd = ::rapidfuzz::detail::simd_avx2;
#    elif defined(RAPIDFUZZ_NEON)
namespace seaweed_simd = ::rapidfuzz::detail::simd_neon;
#    else
namespace seaweed_simd = ::rapidfuzz::detail::simd_sse2;
#    endif

/* The type of the strands (and characters). SSE2 only has a signed max (the unsigned one is SSE4.1, and there
 * is no 32 bit one at all), so there the strands are signed. AVX2 and NEON have unsigned versions. */
#    if defined(RAPIDFUZZ_AVX2) || defined(RAPIDFUZZ_NEON)
using SeaweedStrand16 = uint16_t;
using SeaweedStrand32 = uint32_t;
#    else
using SeaweedStrand16 = int16_t;
using SeaweedStrand32 = int32_t;
#    endif

template <typename T>
using SeaweedVec = seaweed_simd::native_simd<T>;
#else
using SeaweedStrand16 = uint16_t;
using SeaweedStrand32 = uint32_t;
#endif

/* T is the type of the strands and characters: SeaweedStrand16 or SeaweedStrand32. The scalar comb has no
 * vectors, which makes every size below that depends on lanes() zero. */
template <typename T>
struct SeaweedTraits {
#ifdef RAPIDFUZZ_SIMD
    using Vec = SeaweedVec<T>;

    static constexpr size_t lanes()
    {
        return Vec::size;
    }
#else
    static constexpr size_t lanes()
    {
        return 0;
    }
#endif

    /* The strands are numbered 0 .. len1 + len2 - 1 and have to fit into the lanes. */
    static constexpr uint64_t max_strands()
    {
        return uint64_t(std::numeric_limits<T>::max()) + 1;
    }

    /* h, v and s1_rev have to be readable and writable for this many elements after their end, since the
     * last vector of a diagonal usually covers cells that are not part of it */
    static constexpr size_t padding()
    {
        return lanes();
    }

    /* s2 has to be readable for this many elements before and after it, see seaweed_comb_registers */
    static constexpr size_t s2_padding()
    {
        return 4 * lanes();
    }

    /* number of rows that seaweed_comb_registers supports */
    static constexpr size_t register_rows()
    {
        return 4 * lanes();
    }
};

/* ------------------------------------------------------------------------------------------------------
 * 2. The combing
 *
 * All variants take the characters as ids of the same width as the strands, so
 * the comparison is a single lane compare. T is SeaweedStrand16 or SeaweedStrand32, and the strands (< len1 +
 * len2) have to be below SeaweedTraits<T>::max_strands(). s1 is passed reversed. h[len1 - 1 - i] / v[j] hold
 * the strand leaving row i to the right / column j at the bottom.
 * ------------------------------------------------------------------------------------------------------ */

template <typename T>
void seaweed_init_strands(size_t len1, size_t len2, T* h, T* v)
{
    for (size_t i = 0; i < len1; ++i)
        h[i] = static_cast<T>(i);
    for (size_t j = 0; j < len2; ++j)
        v[j] = static_cast<T>(len1 + j);
}

/* The cells of anti-diagonal d are independent of each other and contiguous in memory (s1 is reversed):
 * cell k of the diagonal combs s1_rev[row + k] against s2[col + k], with the strands h[row + k] and
 * v[col + k]. */
struct SeaweedDiagonal {
    size_t col;
    size_t count;
    size_t row;

    SeaweedDiagonal(size_t d, size_t len1, size_t len2)
        : col((d + 1 > len1) ? d + 1 - len1 : 0), count(std::min(d + 1, len2) - col), row(col + len1 - 1 - d)
    {}
};

/* Plain combing, one anti-diagonal at a time. Without SIMD this relies on the auto-vectorizer.
 * On a match the strands pass straight through (swap). On a mismatch they cross unless they already
 * crossed before, which gives (min, max). Only for unsigned strands. */
template <typename T>
void seaweed_comb_scalar(const T* s1_rev, const T* s2, size_t len1, size_t len2, T* h, T* v)
{
    /* the all ones mask of a match is the maximum of T only for unsigned types */
    static_assert(std::is_unsigned<T>::value, "seaweed_comb_scalar needs unsigned strands");

    seaweed_init_strands(len1, len2, h, v);

    for (size_t d = 0; d + 1 < len1 + len2; ++d) {
        const SeaweedDiagonal diag(d, len1, len2);
        T* hp = h + diag.row;
        T* vp = v + diag.col;
        const T* ap = s1_rev + diag.row;
        const T* bp = s2 + diag.col;

        for (size_t k = 0; k < diag.count; ++k) {
            T hs = hp[k];
            T vs = vp[k];
            /* all ones on a match */
            T mask = static_cast<T>(T(0) - static_cast<T>(ap[k] == bp[k]));
            hp[k] = std::min(static_cast<T>(hs | mask), vs);
            vp[k] = std::max(static_cast<T>(vs & ~mask), hs);
        }
    }
}

#ifdef RAPIDFUZZ_SIMD

/* Like seaweed_comb_scalar, but a whole vector of cells of a diagonal is processed at once.
 *
 * Either way the cell outputs the same two strands, possibly swapped, so only the new v is needed:
 *   new_v = match ? hs : max(hs, vs) = max(vs & ~match, hs)      (match is all ones on a match)
 * The lanes in which the strands swap are those where new_v differs from vs, so that
 *   new_h = hs ^ swap and new_v = vs ^ swap.
 * The max is signed with SSE2, which is fine since the strands are signed there (SeaweedStrand16/32), and
 * since vs & ~match is either vs or 0. Note that the library's andnot(a, b) is a & ~b (unlike
 * _mm_andnot_si128).
 *
 * The padding of v may be overwritten, the padding of the other arrays is not modified. */
template <typename T>
void seaweed_comb_simd(const T* s1_rev, const T* s2, size_t len1, size_t len2, T* h, T* v)
{
    using Traits = SeaweedTraits<T>;
    using Vec = typename Traits::Vec;

    seaweed_init_strands(len1, len2, h, v);

    T iota[Vec::size];
    for (size_t i = 0; i < Vec::size; ++i)
        iota[i] = static_cast<T>(i);
    const Vec lane_index(iota);

    /* lanes in which the strands of the cells swap */
    auto swap_mask = [](const Vec& hs, const Vec& vs, const Vec& match) {
        Vec new_v = seaweed_simd::andnot(vs, match).max(hs);
        return new_v ^ vs;
    };

    for (size_t d = 0; d + 1 < len1 + len2; ++d) {
        const SeaweedDiagonal diag(d, len1, len2);
        T* hp = h + diag.row;
        T* vp = v + diag.col;
        const T* ap = s1_rev + diag.row;
        const T* bp = s2 + diag.col;

        size_t k = 0;
        for (; k + Vec::size <= diag.count; k += Vec::size) {
            Vec hs(hp + k);
            Vec vs(vp + k);
            Vec swap = swap_mask(hs, vs, Vec(ap + k) == Vec(bp + k));
            (hs ^ swap).storeu(hp + k);
            (vs ^ swap).storeu(vp + k);
        }

        if (k < diag.count) {
            /* last vector: the lanes beyond the diagonal do not swap, so they keep their old value */
            Vec hs(hp + k);
            Vec vs(vp + k);
            Vec swap = swap_mask(hs, vs, Vec(ap + k) == Vec(bp + k)) &
                       (lane_index < Vec(static_cast<T>(diag.count - k)));
            (hs ^ swap).storeu(hp + k);
            (vs ^ swap).storeu(vp + k);
        }
    }
}

/* Variant of the SIMD comb for up to N <= 4 vectors of rows (64 rows with 16 bit strands on AVX2). Each
 * step of seaweed_comb_simd stores the strands of a diagonal and loads them shifted by one lane in the
 * next step, which the CPU cannot forward from the store buffer, so a step takes about as long as that
 * round trip however few cells it has. Here the strands stay in registers instead: lane l holds row
 * len1 - 1 - l, so the strands that move to the next row only have to be shifted down by one lane
 * (shift_down). The characters of s2 are loaded from memory in the order the diagonals reach them.
 *
 * Lanes beyond the last row are "virtual rows above the first row": they hold the strands of the columns
 * that are going to enter, and never match. Rows that have not started yet hold a strand that is larger
 * than every other one (inert), which every cell passes on. Cells outside of the grid are not allowed to
 * match, since that would swap strands in a row. All strands in the vectors stay below max_strands, which
 * is why the grid is only supported while len1 + len2 + register_rows() is below it.
 *
 * Needs s2 to be readable for SeaweedTraits<T>::s2_padding() elements before and after it. */
template <typename T, size_t N>
void seaweed_comb_registers_n(const T* s1_rev, const T* s2, size_t len1, size_t len2, T* h, T* v)
{
    using Traits = SeaweedTraits<T>;
    using Vec = typename Traits::Vec;
    constexpr size_t S = Vec::size;
    constexpr size_t L = N * S; /* number of lanes, rows + virtual rows */
    const T inert = static_cast<T>(Traits::max_strands() - 1);

    /* The state has to stay in local variables: as members of an object that is not completely inlined,
     * clang keeps it in memory, since the stores to v may alias it. */
    T tmp[L];
    Vec chars[N]; /* characters of s1 */
    Vec hs[N];    /* strand moving right in the row of every lane */
    Vec vs[N];    /* strand moving down in the column of every lane */
    detail::unroll<size_t, N>([&](size_t r) { chars[r] = Vec(s1_rev + r * S); });

    for (size_t l = 0; l < L; ++l)
        tmp[l] = (l < len1) ? static_cast<T>(l) : T(0);
    detail::unroll<size_t, N>([&](size_t r) { hs[r] = Vec(tmp + r * S); });

    for (size_t l = 0; l < L; ++l)
        tmp[l] = (l + 1 >= len1) ? static_cast<T>(l + 1) : inert;
    detail::unroll<size_t, N>([&](size_t r) { vs[r] = Vec(tmp + r * S); });

    for (size_t l = 0; l < S; ++l)
        tmp[l] = static_cast<T>(l);
    const Vec lane_index(tmp);
    /* lanes of the last vector that are rows */
    const Vec real_last = lane_index < Vec(static_cast<T>(len1 - (N - 1) * S));
    const Vec one(static_cast<T>(1));
    /* the strand that enters the top lane at the next step */
    Vec next_strand(static_cast<T>(L + 1));

    /* The new v is the next link of the dependency chain, so it is assigned directly instead of through
     * the swap mask (which would only be cancelled again by a compiler that notices). */
    auto update = [&](size_t r, const Vec& match) {
        Vec new_v = seaweed_simd::andnot(vs[r], match).max(hs[r]);
        hs[r] = hs[r] ^ vs[r] ^ new_v;
        vs[r] = new_v;
    };

    /* the cells of vector r on diagonal d that match. The characters of s2 are loaded from memory in
     * the order the diagonals reach them. */
    auto matches = [&](size_t d, size_t r) {
        Vec match = Vec(s2 + (d + r * S) - (len1 - 1)) == chars[r];
        return (r == N - 1) ? (match & real_last) : match;
    };

    /* Combs the diagonal d. All cells are inside of the grid. */
    auto step = [&](size_t d) { detail::unroll<size_t, N>([&](size_t r) { update(r, matches(d, r)); }); };

    /* Combs the diagonal d, where cells outside of the grid are not allowed to match, since that would
     * swap strands in a row. The lanes in [lo, hi) are the cells inside of the grid. */
    auto step_masked = [&](size_t d) {
        const Vec lo(d + 1 < len1 ? static_cast<T>(len1 - 1 - d) : T(0));
        const Vec hi(d >= len2 ? static_cast<T>(len2 + len1 - 1 - d) : static_cast<T>(L));
        detail::unroll<size_t, N>([&](size_t r) {
            Vec lane = lane_index + Vec(static_cast<T>(r * S));
            update(r, matches(d, r) & (lane >= lo) & (lane < hi));
        });
    };

    /* the strands move on to the next row */
    auto shift_down = [&]() {
        detail::unroll<size_t, N - 1>([&](size_t r) { vs[r] = vs[r].shift_down(vs[r + 1]); });
        vs[N - 1] = vs[N - 1].shift_down(next_strand);
        next_strand += one;
    };

    /* lane 0 is the strand leaving the last row, the following lanes are overwritten in later steps */
    auto store = [&](size_t d) { vs[0].storeu(v + (d + 1 - len1)); };

    /* the splitting into three loops keeps the masks out of the loop in the middle, where all the cells
     * are inside of the grid. Without a column that has left the last row there is nothing to store. */
    const size_t steps = len1 + len2 - 1;
    const size_t head = len1 - 1;
    const size_t middle_end = std::max(head, len2);
    size_t d = 0;

    for (; d < head; ++d) {
        step_masked(d);
        shift_down();
    }

    for (; d < middle_end; ++d) {
        step(d);
        store(d);
        shift_down();
    }

    for (; d < steps; ++d) {
        step_masked(d);
        store(d);
        shift_down();
    }

    /* the strands that left the rows to the right */
    detail::unroll<size_t, N>([&](size_t r) { hs[r].storeu(tmp + r * S); });
    for (size_t l = 0; l < len1; ++l)
        h[l] = tmp[l];
}

/* returns false when the grid is not supported, which is when it has more than 4 vectors of rows or the
 * strands in the lanes above the first row would not fit anymore */
template <typename T>
bool seaweed_comb_registers(const T* s1_rev, const T* s2, size_t len1, size_t len2, T* h, T* v)
{
    using Traits = SeaweedTraits<T>;
    constexpr size_t S = Traits::lanes();
    if (len1 == 0 || len1 > Traits::register_rows() ||
        len1 + len2 + Traits::register_rows() >= Traits::max_strands())
        return false;

    switch ((len1 + S - 1) / S) {
    case 1: seaweed_comb_registers_n<T, 1>(s1_rev, s2, len1, len2, h, v); break;
    case 2: seaweed_comb_registers_n<T, 2>(s1_rev, s2, len1, len2, h, v); break;
    case 3: seaweed_comb_registers_n<T, 3>(s1_rev, s2, len1, len2, h, v); break;
    default: seaweed_comb_registers_n<T, 4>(s1_rev, s2, len1, len2, h, v); break;
    }
    return true;
}

#endif /* RAPIDFUZZ_SIMD */

/* ------------------------------------------------------------------------------------------------------
 * 3. Dispatch
 *
 * The arrays have to be padded, see SeaweedTraits<T>::padding() (h, v, s1_rev) and
 * SeaweedTraits<T>::s2_padding() (s2, before and after).
 * ------------------------------------------------------------------------------------------------------ */
template <typename T>
void seaweed_comb(const T* s1_rev, const T* s2, size_t len1, size_t len2, T* h, T* v)
{
#ifdef RAPIDFUZZ_SIMD
    if (seaweed_comb_registers<T>(s1_rev, s2, len1, len2, h, v)) return;
    seaweed_comb_simd<T>(s1_rev, s2, len1, len2, h, v);
#else
    seaweed_comb_scalar<T>(s1_rev, s2, len1, len2, h, v);
#endif
}

/* ------------------------------------------------------------------------------------------------------
 * 4. Input preparation
 * ------------------------------------------------------------------------------------------------------ */

/* All the memory of one call. It is a single allocation: with the default allocator several large
 * buffers are handed back to the system and faulted in again on every call, which costs more than the
 * combing for small inputs. The storage is zero-initialized, which the padding relies on.
 *
 *   s1_rev    s1 as ids, reversed                      len1 (+ padding)
 *   s2        s2 as ids, readable before and after     len2 (+ s2 padding on both sides)
 *   h, v      the strands leaving the grid             len1 / len2 (+ padding)
 *   prefix, window, suffix   the LCS tables of SeaweedLcs
 *
 * s2 is not needed anymore once the strands are combed, so SeaweedLcs builds its end columns there. */
template <typename T>
class SeaweedWorkspace {
public:
    T* s1_rev;
    T* s2;
    T* h;
    T* v;
    T* prefix; /* len1 + 1 */
    T* window; /* len2 - len1 + 1 */
    T* suffix; /* len1 - 1 */

    SeaweedWorkspace(size_t len1, size_t len2)
    {
        constexpr size_t pad = SeaweedTraits<T>::padding();
        constexpr size_t s2_pad = SeaweedTraits<T>::s2_padding();

        const size_t s1_rev_size = len1 + pad;
        const size_t s2_size = s2_pad + len2 + s2_pad;
        const size_t h_size = len1 + pad;
        const size_t v_size = len2 + pad;
        const size_t prefix_size = len1 + 1;
        const size_t window_size = len2 - len1 + 1;
        const size_t suffix_size = len1 - 1;

        m_storage.resize(
            checked_add(s1_rev_size, s2_size, h_size, v_size, prefix_size, window_size, suffix_size));
        T* next = m_storage.data();
        auto take = [&next](size_t size) {
            T* p = next;
            next += size;
            return p;
        };
        s1_rev = take(s1_rev_size);
        s2 = take(s2_size) + s2_pad;
        h = take(h_size);
        v = take(v_size);
        prefix = take(prefix_size);
        window = take(window_size);
        suffix = take(suffix_size);
    }

    /* the pointers point into m_storage */
    SeaweedWorkspace(const SeaweedWorkspace&) = delete;
    SeaweedWorkspace& operator=(const SeaweedWorkspace&) = delete;

private:
    std::vector<T> m_storage;
};

/* Maps the characters to ids of type T, so that two characters are equal exactly when their ids are equal
 * (equality as the pattern match vector defines it, which compares the characters as uint64_t).
 * s1 is stored reversed. s1_rev and s2_ids have to have room for len1 / len2 ids. */
template <typename T, typename InputIt1, typename InputIt2>
void seaweed_char_ids(const Range<InputIt1>& s1, const Range<InputIt2>& s2, T* s1_rev, T* s2_ids)
{
    using CharT1 = iter_value_t<InputIt1>;
    using CharT2 = iter_value_t<InputIt2>;
    const size_t len1 = s1.size();

    /* for characters of the same signedness that fit into T, the (sign extended) value is the id */
    constexpr bool direct = sizeof(CharT1) <= sizeof(T) && sizeof(CharT2) <= sizeof(T) &&
                            std::is_signed<CharT1>::value == std::is_signed<CharT2>::value;
    if (direct) {
        size_t i = len1;
        for (auto ch : s1)
            s1_rev[--i] = static_cast<T>(ch);
        i = 0;
        for (auto ch : s2)
            s2_ids[i++] = static_cast<T>(ch);
        return;
    }

    /* otherwise number the distinct characters of s1. Characters of s2 that do not occur in s1 never match
     * anything, so they get an id that no character of s1 has (ids of s1 are < len1 <= max / 2) */
    std::vector<uint64_t> keys;
    keys.reserve(len1);
    for (auto ch : s1)
        keys.push_back(static_cast<uint64_t>(ch));
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());

    auto id_of = [&](uint64_t key) {
        auto it = std::lower_bound(keys.begin(), keys.end(), key);
        if (it == keys.end() || *it != key) return static_cast<T>(~T(0));
        return static_cast<T>(it - keys.begin());
    };

    size_t i = len1;
    for (auto ch : s1)
        s1_rev[--i] = id_of(static_cast<uint64_t>(ch));
    i = 0;
    for (auto ch : s2)
        s2_ids[i++] = id_of(static_cast<uint64_t>(ch));
}

/* ------------------------------------------------------------------------------------------------------
 * 5. LCS tables
 * ------------------------------------------------------------------------------------------------------ */

/* LCS of s1 with all prefixes, windows and suffixes of s2: combs the strands and turns them into tables.
 * All values are below len1 + len2, so they fit into the strand type T. The memory of the object is a
 * single SeaweedWorkspace. */
template <typename T>
class SeaweedLcs {
    SeaweedWorkspace<T> m_ws;
    size_t m_len2_minus_len1;

public:
    /* requires 0 < len1 <= len2 and len1 + len2 < SeaweedTraits<T>::max_strands() */
    template <typename InputIt1, typename InputIt2>
    SeaweedLcs(const Range<InputIt1>& s1, const Range<InputIt2>& s2)
        : m_ws(s1.size(), s2.size()), m_len2_minus_len1(s2.size() - s1.size())
    {
        const size_t len1 = s1.size();
        const size_t len2 = s2.size();

        seaweed_char_ids(s1, s2, m_ws.s1_rev, m_ws.s2);
        seaweed_comb<T>(m_ws.s1_rev, m_ws.s2, len1, len2, m_ws.h, m_ws.v);

        /* s2 is not needed anymore, so the end columns are built in its memory */
        const Strands strands(m_ws.v, m_ws.s2, len1, len2);

        size_t inside = 0;
        build_prefix(m_ws.prefix, strands, inside);
        m_ws.window[0] = m_ws.prefix[len1];
        slide_window(m_ws.window, strands, inside);
        build_suffix(m_ws.suffix, m_len2_minus_len1 + 1, strands, inside);
    }

    /* LCS of s1 and s2[0:k], k = 1..len1 */
    size_t prefix_lcs(size_t k) const
    {
        return static_cast<size_t>(m_ws.prefix[k]);
    }

    /* LCS of s1 and s2[i:i+len1], i = 0..len2-len1 */
    size_t window_lcs(size_t i) const
    {
        return static_cast<size_t>(m_ws.window[i]);
    }

    /* LCS of s1 and s2[i:], i = len2-len1..len2-1 */
    size_t suffix_lcs(size_t i) const
    {
        /* the first suffix is the last window */
        return static_cast<size_t>((i == m_len2_minus_len1) ? m_ws.window[i]
                                                            : m_ws.suffix[i - m_len2_minus_len1 - 1]);
    }

    /* the pointers point into m_ws */
    SeaweedLcs(const SeaweedLcs&) = delete;
    SeaweedLcs& operator=(const SeaweedLcs&) = delete;

private:
    /* the top->bottom strands of the combed grid */
    struct Strands {
        const T* v;
        T* end_col;
        size_t len1;
        size_t len2;

        /* end_col[s]: bottom column where the strand starting at top column s ends, the maximum of T
         * (which is never a column) if it leaves through the right side */
        Strands(const T* v_, T* end_col_, size_t len1_, size_t len2_)
            : v(v_), end_col(end_col_), len1(len1_), len2(len2_)
        {
            std::fill(end_col, end_col + len2, std::numeric_limits<T>::max());
            for (size_t t = 0; t < len2; ++t) {
                size_t strand = static_cast<size_t>(v[t]);
                if (strand >= len1) end_col[strand - len1] = static_cast<T>(t);
            }
        }

        /* the top column where the strand ending at bottom column t started, which wraps around to a
         * huge number if it entered from the left */
        size_t start_col(size_t t) const
        {
            return static_cast<size_t>(v[t]) - len1;
        }

        static size_t in_range(size_t x, size_t first, size_t last)
        {
            return static_cast<size_t>((x - first) < (last - first));
        }

        /* number of top->bottom strands that start or end at column k and start and end in the columns
         * [first, last). A strand that starts and ends at k is only counted once. */
        size_t at_column(size_t k, size_t first, size_t last) const
        {
            const size_t end = static_cast<size_t>(end_col[k]);
            return in_range(end, first, last) + in_range(start_col(k), first, last) - (end == k);
        }
    };

    /* number of top->bottom strands that start and end in the columns [0, k] */
    static void build_prefix(T* prefix_out, const Strands& strands, size_t& inside)
    {
        for (size_t k = 0; k < strands.len1; ++k) {
            inside += strands.at_column(k, 0, k + 1);
            prefix_out[k + 1] = static_cast<T>(k + 1 - inside);
        }
    }

    /* moves the window of length len1 over s2 */
    static void slide_window(T* window_out, const Strands& strands, size_t& inside)
    {
        const size_t len1 = strands.len1;
        for (size_t i = 0; i + len1 < strands.len2; ++i) {
            size_t j = i + len1;
            inside -= strands.at_column(i, i, j);
            inside += strands.at_column(j, i + 1, j + 1);
            window_out[i + 1] = static_cast<T>(len1 - inside);
        }
    }

    /* shrinks the last window to the suffixes */
    static void build_suffix(T* suffix_out, size_t first, const Strands& strands, size_t& inside)
    {
        const size_t len2 = strands.len2;
        for (size_t k = len2 - strands.len1; k + 1 < len2; ++k) {
            inside -= strands.at_column(k, k, len2);
            suffix_out[k + 1 - first] = static_cast<T>(len2 - k - 1 - inside);
        }
    }
};

} // namespace detail
} // namespace rapidfuzz
