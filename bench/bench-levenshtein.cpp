#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <rapidfuzz/distance/Levenshtein.hpp>
#include <string>
#include <vector>

// Define another benchmark
static void BM_LevWeightedDist1(benchmark::State& state)
{
    std::string a = "aaaaa aaaaa";
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_distance(a, a));
    }
    state.SetLabel("Similar Strings");
}

static void BM_LevWeightedDist2(benchmark::State& state)
{
    std::string a = "aaaaa aaaaa";
    std::string b = "bbbbb bbbbb";
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_distance(a, b));
    }
    state.SetLabel("Different Strings");
}

static void BM_LevNormWeightedDist1(benchmark::State& state)
{
    std::string a = "aaaaa aaaaa";
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_normalized_distance(a, a));
    }
    state.SetLabel("Similar Strings");
}

static void BM_LevNormWeightedDist2(benchmark::State& state)
{
    std::string a = "aaaaa aaaaa";
    std::string b = "bbbbb bbbbb";
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_normalized_distance(a, b));
    }
    state.SetLabel("Different Strings");
}

static void BM_LevLongSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = std::string("a") + str_multiply(std::string("b"), (len - 2)) + std::string("a");
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, score_cutoff));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

static void BM_LevLongNonSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = str_multiply(std::string("a"), len);
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::levenshtein_distance(s1, s2, {1, 1, 1}, score_cutoff));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen>
static void BM_Levenshtein(benchmark::State& state)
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
                benchmark::DoNotOptimize(rapidfuzz::levenshtein_distance(seq1[i], seq2[j]));

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen>
static void BM_Levenshtein_Cached(benchmark::State& state)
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
            rapidfuzz::CachedLevenshtein<typename Charset::char_type> scorer(str1);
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
static void BM_Levenshtein_Long(benchmark::State& state)
{
    size_t len = static_cast<size_t>(state.range(0));
    size_t score_cutoff = static_cast<size_t>(state.range(1));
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
            rapidfuzz::CachedLevenshtein<typename Charset::char_type> scorer(seq1[i]);
            benchmark::DoNotOptimize(scorer.distance(seq2[i], score_cutoff));
        }
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

#ifdef RAPIDFUZZ_SIMD
template <typename Charset, size_t MaxLen>
static void BM_Levenshtein_SIMD(benchmark::State& state)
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
        rapidfuzz::experimental::MultiLevenshtein<MaxLen> scorer(seq1.size());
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

BENCHMARK(BM_LevLongSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK(BM_LevLongNonSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK(BM_LevWeightedDist1);
BENCHMARK(BM_LevWeightedDist2);

BENCHMARK(BM_LevNormWeightedDist1);
BENCHMARK(BM_LevNormWeightedDist2);

BENCHMARK_CHARSETS(BM_Levenshtein, 8);
BENCHMARK_CHARSETS(BM_Levenshtein, 16);
BENCHMARK_CHARSETS(BM_Levenshtein, 32);
BENCHMARK_CHARSETS(BM_Levenshtein, 64);

BENCHMARK_CHARSETS(BM_Levenshtein_Cached, 8);
BENCHMARK_CHARSETS(BM_Levenshtein_Cached, 16);
BENCHMARK_CHARSETS(BM_Levenshtein_Cached, 32);
BENCHMARK_CHARSETS(BM_Levenshtein_Cached, 64);

/* no cutoff, banded and small band (a band of 41 characters fits into a single word) */
static const auto levenshtein_long_args = [](auto* b) {
    for (int64_t len : {100, 250, 500, 1000, 3000}) {
        b->Args({len, len});
        b->Args({len, len / 8});
        b->Args({len, 20});
    }
};

BENCHMARK_TEMPLATE(BM_Levenshtein_Long, Char)->Apply(levenshtein_long_args);
BENCHMARK_TEMPLATE(BM_Levenshtein_Long, U16Ascii)->Apply(levenshtein_long_args);
BENCHMARK_TEMPLATE(BM_Levenshtein_Long, U16Wide)->Apply(levenshtein_long_args);
BENCHMARK_TEMPLATE(BM_Levenshtein_Long, U16Wide300)->Apply(levenshtein_long_args);

#ifdef RAPIDFUZZ_SIMD
BENCHMARK_CHARSETS(BM_Levenshtein_SIMD, 8);
BENCHMARK_CHARSETS(BM_Levenshtein_SIMD, 16);
BENCHMARK_CHARSETS(BM_Levenshtein_SIMD, 32);
BENCHMARK_CHARSETS(BM_Levenshtein_SIMD, 64);
#endif

BENCHMARK_MAIN();