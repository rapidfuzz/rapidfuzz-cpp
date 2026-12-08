#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <rapidfuzz/distance/OSA.hpp>
#include <string>
#include <vector>

template <typename Charset, size_t MaxLen>
static void BM_OSA(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 256; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen));

    size_t num = 0;
    for (auto _ : state) {
        for (size_t j = 0; j < seq2.size(); ++j)
            for (size_t i = 0; i < seq1.size(); ++i)
                benchmark::DoNotOptimize(rapidfuzz::osa_distance(seq1[i], seq2[j]));

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen>
static void BM_OSA_Cached(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 256; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen));

    size_t num = 0;
    for (auto _ : state) {
        for (const auto& str1 : seq1) {
            rapidfuzz::CachedOSA<typename Charset::char_type> scorer(str1);
            for (size_t j = 0; j < seq2.size(); ++j)
                benchmark::DoNotOptimize(scorer.distance(seq2[j]));
        }
        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset>
static void BM_OSA_Long(benchmark::State& state)
{
    size_t len = static_cast<size_t>(state.range(0));
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 16; i++) {
        seq1.push_back(generate<Charset>(engine, len));
        seq2.push_back(mutate<Charset>(engine, seq1.back()));
    }

    size_t num = 0;
    for (auto _ : state) {
        for (size_t i = 0; i < seq1.size(); ++i) {
            rapidfuzz::CachedOSA<typename Charset::char_type> scorer(seq1[i]);
            benchmark::DoNotOptimize(scorer.distance(seq2[i]));
        }
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

#ifdef RAPIDFUZZ_SIMD
template <typename Charset, size_t MaxLen>
static void BM_OSA_SIMD(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    std::vector<size_t> results(64);
    for (int i = 0; i < 64; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen));

    size_t num = 0;
    for (auto _ : state) {
        rapidfuzz::experimental::MultiOSA<MaxLen> scorer(seq1.size());
        for (const auto& str1 : seq1)
            scorer.insert(str1);

        for (const auto& str2 : seq2)
            scorer.distance(&results[0], results.size(), str2);

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
#endif

BENCHMARK_CHARSETS(BM_OSA, 8);
BENCHMARK_CHARSETS(BM_OSA, 16);
BENCHMARK_CHARSETS(BM_OSA, 32);
BENCHMARK_CHARSETS(BM_OSA, 64);

BENCHMARK_CHARSETS(BM_OSA_Cached, 8);
BENCHMARK_CHARSETS(BM_OSA_Cached, 16);
BENCHMARK_CHARSETS(BM_OSA_Cached, 32);
BENCHMARK_CHARSETS(BM_OSA_Cached, 64);

BENCHMARK_TEMPLATE(BM_OSA_Long, Char)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_OSA_Long, U16Ascii)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_OSA_Long, U16Wide)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_OSA_Long, U16Wide300)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);

#ifdef RAPIDFUZZ_SIMD
BENCHMARK_CHARSETS(BM_OSA_SIMD, 8);
BENCHMARK_CHARSETS(BM_OSA_SIMD, 16);
BENCHMARK_CHARSETS(BM_OSA_SIMD, 32);
BENCHMARK_CHARSETS(BM_OSA_SIMD, 64);
#endif

BENCHMARK_MAIN();
