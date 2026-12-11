/* SPDX-License-Identifier: MIT */
/* Copyright © 2020 Max Bachmann */

#pragma once

#if ((defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) || __cplusplus >= 201703L)
#    define RAPIDFUZZ_DEDUCTION_GUIDES
#endif

/* older versions of msvc have bugs in their if constexpr support
 * see https://github.com/rapidfuzz/rapidfuzz-cpp/issues/122
 * since we don't know the exact version this was fixed in, use the earliest we could test
 */
#if defined(_MSC_VER) && _MSC_VER < 1920
#    define RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE 0
#    define RAPIDFUZZ_IF_CONSTEXPR if
#elif ((defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) || __cplusplus >= 201703L)
#    define RAPIDFUZZ_DEDUCTION_GUIDES
#    define RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE 1
#    define RAPIDFUZZ_IF_CONSTEXPR if constexpr
#else
#    define RAPIDFUZZ_IF_CONSTEXPR_AVAILABLE 0
#    define RAPIDFUZZ_IF_CONSTEXPR if
#endif

#if defined(_MSC_VER) && !defined(__clang__) && _MSC_VER < 1910
#    define RAPIDFUZZ_CONSTEXPR_CXX14 inline
#elif ((defined(_MSVC_LANG) && _MSVC_LANG >= 201402L) || __cplusplus >= 201402L)
#    define RAPIDFUZZ_CONSTEXPR_CXX14 constexpr
#else
#    define RAPIDFUZZ_CONSTEXPR_CXX14 inline
#endif

/* MSVC does not inline unroll in hot loops: it calls a function for every character and keeps the
 * interleaved vectors in memory. RAPIDFUZZ_FORCE_INLINE forces the helpers inline and
 * RAPIDFUZZ_FORCE_INLINE_CALLS the calls to the lambdas passed to them (accepted in C++14 and C++17 since
 * MSVC 19.37). GCC and Clang are left alone, since forcing it there makes some loops slower.
 * Only for functions that are already inline; place it after inline or constexpr */
#if defined(_MSC_VER) && !defined(__clang__)
#    define RAPIDFUZZ_FORCE_INLINE __forceinline
#else
#    define RAPIDFUZZ_FORCE_INLINE
#endif

#if defined(_MSC_VER) && !defined(__clang__) && _MSC_VER >= 1937
#    define RAPIDFUZZ_FORCE_INLINE_CALLS [[msvc::forceinline_calls]]
#else
#    define RAPIDFUZZ_FORCE_INLINE_CALLS
#endif

/* Keeps rarely used code out of line, so the compiler does not add code for it in front of the common case.
 * Place it in front of the return type */
#if defined(_MSC_VER) && !defined(__clang__)
#    define RAPIDFUZZ_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#    define RAPIDFUZZ_NOINLINE __attribute__((noinline))
#else
#    define RAPIDFUZZ_NOINLINE
#endif

/* little endian is assumed, since the compilers that do not define __BYTE_ORDER__ (e.g. MSVC) only target
 * little endian */
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#    define RAPIDFUZZ_BIG_ENDIAN
#endif
