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
        rapidfuzz::experimental::MultiOSAShort<MaxLen> scorer(seq1.size());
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

template <typename Charset>
static void BM_OSA_Long_Scalar(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    std::vector<rapidfuzz::CachedOSA<typename Charset::char_type>> scorers;
    for (const auto& s : data.seq1)
        scorers.emplace_back(s);

    size_t num = 0;
    for (auto _ : state) {
        for (const auto& s2 : data.seq2)
            for (const auto& scorer : scorers)
                benchmark::DoNotOptimize(scorer.distance(s2, cutoff));
        num += data.seq1.size() * data.seq2.size();
    }
    set_counters(state, num);
}

#ifdef RAPIDFUZZ_SIMD
template <typename Charset>
static void BM_OSA_Long_Multi(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    rapidfuzz::experimental::MultiOSALong scorer(data.seq1.size(), data.max_len);
    for (const auto& s : data.seq1)
        scorer.insert(s);
    std::vector<size_t> results(scorer.result_count());

    size_t num = 0;
    for (auto _ : state) {
        for (const auto& s2 : data.seq2) {
            scorer.distance(results.data(), results.size(), s2, cutoff);
            benchmark::DoNotOptimize(results.data());
        }
        num += data.seq1.size() * data.seq2.size();
    }
    set_counters(state, num);
}
#endif

/* no cutoff and banded */
static const auto osa_multi_long_args = [](auto* b) {
    for (int64_t len : {80, 130, 200, 500, 1000, 2000, 5000}) {
        b->Args({len, 0});
        b->Args({len, len / 4});
    }
};

/* small score cutoffs: 0-3, 4-31, 32-64 and larger */
static const auto osa_multi_long_cutoff_args = [](auto* b) {
    for (int64_t len : {200, 1000, 5000})
        for (int64_t cutoff : {2, 3, 8, 31, 32, 50, 64, 100, 200})
            b->Args({len, cutoff});
};

BENCHMARK_TEMPLATE(BM_OSA_Long_Scalar, Char)->Apply(osa_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_OSA_Long_Multi, Char)->Apply(osa_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_OSA_Long_Scalar, U16Wide)->Apply(osa_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_OSA_Long_Multi, U16Wide)->Apply(osa_multi_long_args);
#endif

BENCHMARK_TEMPLATE(BM_OSA_Long_Scalar, Char)->Apply(osa_multi_long_cutoff_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_OSA_Long_Multi, Char)->Apply(osa_multi_long_cutoff_args);
#endif

BENCHMARK_MAIN();
