#pragma once

#include <benchmark/benchmark.h>
#include <limits>
#include <random>
#include <stddef.h>
#include <string>
#include <vector>

/*
 * character sets, which exercise the different storage paths of the pattern match vectors
 */

/* std::string */
struct Char {
    using char_type = char;
    static constexpr size_t size = 62;
    static char_type get(size_t i)
    {
        return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"[i];
    }
};

/* the characters of Char in a std::u16string */
struct U16Ascii {
    using char_type = char16_t;
    static constexpr size_t size = Char::size;
    static char_type get(size_t i)
    {
        return static_cast<char_type>(Char::get(i));
    }
};

/* characters above 255, which are stored in a hashmap */
struct U16Wide {
    using char_type = char16_t;
    static constexpr size_t size = Char::size;
    static char_type get(size_t i)
    {
        return static_cast<char_type>(1000 + i);
    }
};

/* more distinct characters above 255, which leads to more collisions in the hashmap */
struct U16Wide300 {
    using char_type = char16_t;
    static constexpr size_t size = 300;
    static char_type get(size_t i)
    {
        return static_cast<char_type>(1000 + i);
    }
};

template <typename Charset>
using Str = std::basic_string<typename Charset::char_type>;

/* the seed is fixed, so every run benchmarks the same strings */
inline std::mt19937 make_engine()
{
    return std::mt19937(42);
}

template <typename Charset>
Str<Charset> generate(std::mt19937& engine, size_t len)
{
    std::uniform_int_distribution<size_t> dist(0, Charset::size - 1);
    Str<Charset> str;
    for (size_t i = 0; i < len; i++)
        str += Charset::get(dist(engine));
    return str;
}

/* replaces every 20th character on average, so the result stays inside the band of the banded algorithms */
template <typename Charset>
Str<Charset> mutate(std::mt19937& engine, Str<Charset> str)
{
    if (str.empty()) return str;

    std::uniform_int_distribution<size_t> pos(0, str.size() - 1);
    std::uniform_int_distribution<size_t> dist(0, Charset::size - 1);
    for (size_t i = 0; i < str.size() / 20; i++)
        str[pos(engine)] = Charset::get(dist(engine));
    return str;
}

template <typename T>
std::basic_string<T> str_multiply(std::basic_string<T> a, size_t b)
{
    std::basic_string<T> output;
    while (b--)
        output += a;

    return output;
}

#define BENCHMARK_CHARSETS(func, ...)                                                                        \
    BENCHMARK_TEMPLATE(func, Char, __VA_ARGS__);                                                             \
    BENCHMARK_TEMPLATE(func, U16Ascii, __VA_ARGS__);                                                         \
    BENCHMARK_TEMPLATE(func, U16Wide, __VA_ARGS__);                                                          \
    BENCHMARK_TEMPLATE(func, U16Wide300, __VA_ARGS__)

/*
 * Strings for the benchmarks of the scorers for long strings: variations of one base string with slightly
 * different lengths, so they all need the same number of 64 bit blocks.
 */
static constexpr size_t string_count = 8;
static constexpr size_t query_count = 2;

template <typename Charset>
struct LongStrings {
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    size_t max_len = 0;

    explicit LongStrings(size_t len)
    {
        std::mt19937 engine = make_engine();
        Str<Charset> base = generate<Charset>(engine, len);
        for (size_t i = 0; i < string_count; ++i) {
            seq1.push_back(mutate<Charset>(engine, base.substr(0, len - i % 5)));
            max_len = std::max(max_len, seq1.back().size());
        }
        for (size_t i = 0; i < query_count; ++i)
            seq2.push_back(mutate<Charset>(engine, base.substr(0, len - (i * 3) % 7)));
    }
};


inline size_t get_cutoff(const benchmark::State& state)
{
    size_t cutoff = static_cast<size_t>(state.range(1));
    return cutoff ? cutoff : std::numeric_limits<size_t>::max();
}

inline void set_counters(benchmark::State& state, size_t num)
{
    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

