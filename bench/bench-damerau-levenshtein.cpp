#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <limits>
#include <rapidfuzz/distance/DamerauLevenshtein.hpp>
#include <string>
#include <vector>

/* random strings without any cutoff, so the distance is close to the length */
template <typename Charset, size_t MaxLen>
static void BM_DamerauLevenshtein(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 64; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen));
    for (int i = 0; i < 256; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen));

    size_t num = 0;
    for (auto _ : state) {
        for (size_t j = 0; j < seq2.size(); ++j)
            for (size_t i = 0; i < seq1.size(); ++i)
                benchmark::DoNotOptimize(rapidfuzz::damerau_levenshtein_distance(seq1[i], seq2[j]));

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

/* similar strings (about 5% replaced). Arg(0) = length, Arg(1) = score_cutoff (0 means no cutoff) */
template <typename Charset>
static void BM_DamerauLevenshtein_Long(benchmark::State& state)
{
    size_t len = static_cast<size_t>(state.range(0));
    size_t cutoff =
        state.range(1) == 0 ? std::numeric_limits<size_t>::max() : static_cast<size_t>(state.range(1));
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 16; i++) {
        seq1.push_back(generate<Charset>(engine, len));
        seq2.push_back(mutate<Charset>(engine, seq1.back()));
    }

    size_t num = 0;
    for (auto _ : state) {
        for (size_t i = 0; i < seq1.size(); ++i)
            benchmark::DoNotOptimize(rapidfuzz::damerau_levenshtein_distance(seq1[i], seq2[i], cutoff));
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

/* dissimilar strings with a small cutoff: the typical "is it within k edits" lookup */
template <typename Charset>
static void BM_DamerauLevenshtein_Reject(benchmark::State& state)
{
    size_t len = static_cast<size_t>(state.range(0));
    size_t cutoff = static_cast<size_t>(state.range(1));
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 16; i++) {
        seq1.push_back(generate<Charset>(engine, len));
        seq2.push_back(generate<Charset>(engine, len));
    }

    size_t num = 0;
    for (auto _ : state) {
        for (size_t i = 0; i < seq1.size(); ++i)
            benchmark::DoNotOptimize(rapidfuzz::damerau_levenshtein_distance(seq1[i], seq2[i], cutoff));
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

BENCHMARK_CHARSETS(BM_DamerauLevenshtein, 8);
BENCHMARK_CHARSETS(BM_DamerauLevenshtein, 32);
BENCHMARK_CHARSETS(BM_DamerauLevenshtein, 64);

#define DL_LONG_ARGS                                                                                         \
    ->Args({250, 0})                                                                                         \
        ->Args({250, 16})                                                                                    \
        ->Args({1000, 0})                                                                                    \
        ->Args({1000, 16})                                                                                   \
        ->Args({1000, 64})                                                                                   \
        ->Args({3000, 0})                                                                                    \
        ->Args({3000, 16})                                                                                   \
        ->Args({3000, 64})
BENCHMARK_TEMPLATE(BM_DamerauLevenshtein_Long, Char) DL_LONG_ARGS;
BENCHMARK_TEMPLATE(BM_DamerauLevenshtein_Long, U16Wide) DL_LONG_ARGS;

BENCHMARK_TEMPLATE(BM_DamerauLevenshtein_Reject, Char)->Args({1000, 8})->Args({1000, 64})->Args({3000, 8});
BENCHMARK_TEMPLATE(BM_DamerauLevenshtein_Reject, U16Wide)->Args({1000, 8})->Args({1000, 64})->Args({3000, 8});

BENCHMARK_MAIN();
