#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <rapidfuzz/distance/Jaro.hpp>
#include <string>
#include <vector>

static void BM_JaroLongSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = std::string("a") + str_multiply(std::string("b"), (len - 2)) + std::string("a");
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::jaro_similarity(s1, s2));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

static void BM_JaroLongNonSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = str_multiply(std::string("a"), len);
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::jaro_similarity(s1, s2));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

#ifdef RAPIDFUZZ_SIMD
template <typename Charset, size_t MaxLen1, size_t MaxLen2>
static void BM_Jaro_SIMD(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    std::vector<double> results(64);
    for (int i = 0; i < 64; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen1));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen2));

    size_t num = 0;
    for (auto _ : state) {
        rapidfuzz::experimental::MultiJaroShort<MaxLen1> scorer(seq1.size());
        for (const auto& str1 : seq1)
            scorer.insert(str1);

        for (const auto& str2 : seq2)
            scorer.similarity(&results[0], results.size(), str2);

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
#endif

template <typename Charset, size_t MaxLen1, size_t MaxLen2>
static void BM_Jaro(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 256; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen1));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen2));

    size_t num = 0;
    for (auto _ : state) {
        for (size_t j = 0; j < seq2.size(); ++j)
            for (size_t i = 0; i < seq1.size(); ++i)
                benchmark::DoNotOptimize(rapidfuzz::jaro_similarity(seq1[i], seq2[j]));

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen1, size_t MaxLen2>
static void BM_Jaro_Cached(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 256; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen1));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen2));

    size_t num = 0;
    for (auto _ : state) {
        for (const auto& str1 : seq1) {
            rapidfuzz::CachedJaro<typename Charset::char_type> scorer(str1);
            for (size_t j = 0; j < seq2.size(); ++j)
                benchmark::DoNotOptimize(scorer.similarity(seq2[j]));
        }
        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset>
static void BM_Jaro_Long(benchmark::State& state)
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
            rapidfuzz::CachedJaro<typename Charset::char_type> scorer(seq1[i]);
            benchmark::DoNotOptimize(scorer.similarity(seq2[i]));
        }
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

BENCHMARK_CHARSETS(BM_Jaro, 8, 8);
BENCHMARK_CHARSETS(BM_Jaro, 16, 16);
BENCHMARK_CHARSETS(BM_Jaro, 32, 32);
BENCHMARK_CHARSETS(BM_Jaro, 64, 64);

BENCHMARK_CHARSETS(BM_Jaro_Cached, 8, 8);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 16, 16);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 32, 32);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 64, 64);

#ifdef RAPIDFUZZ_SIMD
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 8, 8);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 16, 16);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 32, 32);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 64, 64);
#endif

BENCHMARK_CHARSETS(BM_Jaro, 8, 1000);
BENCHMARK_CHARSETS(BM_Jaro, 16, 1000);
BENCHMARK_CHARSETS(BM_Jaro, 32, 1000);
BENCHMARK_CHARSETS(BM_Jaro, 64, 1000);

BENCHMARK_CHARSETS(BM_Jaro_Cached, 8, 1000);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 16, 1000);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 32, 1000);
BENCHMARK_CHARSETS(BM_Jaro_Cached, 64, 1000);

#ifdef RAPIDFUZZ_SIMD
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 8, 1000);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 16, 1000);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 32, 1000);
BENCHMARK_CHARSETS(BM_Jaro_SIMD, 64, 1000);
#endif

BENCHMARK_TEMPLATE(BM_Jaro_Long, Char)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_Jaro_Long, U16Ascii)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_Jaro_Long, U16Wide)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);
BENCHMARK_TEMPLATE(BM_Jaro_Long, U16Wide300)->Arg(100)->Arg(250)->Arg(500)->Arg(1000)->Arg(3000);

BENCHMARK(BM_JaroLongSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK(BM_JaroLongNonSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK_MAIN();