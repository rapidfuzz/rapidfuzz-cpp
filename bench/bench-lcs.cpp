#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <rapidfuzz/distance/Indel.hpp>
#include <rapidfuzz/distance/LCSseq.hpp>
#include <string>
#include <vector>

static void BM_LcsLongSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = std::string("a") + str_multiply(std::string("b"), (len - 2)) + std::string("a");
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::lcs_seq_distance(s1, s2, score_cutoff));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

static void BM_LcsLongNonSimilarSequence(benchmark::State& state)
{
    size_t len = state.range(0);
    size_t score_cutoff = state.range(1);
    std::string s1 = str_multiply(std::string("a"), len);
    std::string s2 = str_multiply(std::string("b"), len);

    size_t num = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(rapidfuzz::lcs_seq_distance(s1, s2, score_cutoff));
        ++num;
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num * len), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num * len),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen>
static void BM_LCS(benchmark::State& state)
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
                benchmark::DoNotOptimize(rapidfuzz::lcs_seq_distance(seq1[i], seq2[j]));

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

template <typename Charset, size_t MaxLen>
static void BM_LCS_Cached(benchmark::State& state)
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
            rapidfuzz::CachedLCSseq<typename Charset::char_type> scorer(str1);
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
static void BM_LCS_Long(benchmark::State& state)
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
            rapidfuzz::CachedLCSseq<typename Charset::char_type> scorer(seq1[i]);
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
static void BM_LCS_SIMD(benchmark::State& state)
{
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    std::vector<size_t> results(32 * 3 * 4);
    for (int i = 0; i < 32 * 3 * 4; i++)
        seq1.push_back(generate<Charset>(engine, MaxLen));
    for (int i = 0; i < 10000; i++)
        seq2.push_back(generate<Charset>(engine, MaxLen));

    size_t num = 0;
    for (auto _ : state) {
        rapidfuzz::experimental::MultiLCSseqShort<MaxLen> scorer(seq1.size());
        for (const auto& str1 : seq1)
            scorer.insert(str1);

        for (const auto& str2 : seq2) {
            size_t score_cutoff = 0;
            benchmark::DoNotOptimize(score_cutoff);
            scorer.similarity(&results[0], results.size(), str2, score_cutoff);
        }

        num += seq1.size() * seq2.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
#endif

BENCHMARK(BM_LcsLongSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 100})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK(BM_LcsLongNonSimilarSequence)
    ->Args({100, 30})
    ->Args({500, 30})
    ->Args({5000, 30})
    ->Args({10000, 30})
    ->Args({20000, 30})
    ->Args({50000, 30});

BENCHMARK_CHARSETS(BM_LCS, 8);
BENCHMARK_CHARSETS(BM_LCS, 16);
BENCHMARK_CHARSETS(BM_LCS, 32);
BENCHMARK_CHARSETS(BM_LCS, 64);

BENCHMARK_CHARSETS(BM_LCS_Cached, 8);
BENCHMARK_CHARSETS(BM_LCS_Cached, 16);
BENCHMARK_CHARSETS(BM_LCS_Cached, 32);
BENCHMARK_CHARSETS(BM_LCS_Cached, 64);

/* no cutoff and banded */
static const auto lcs_long_args = [](auto* b) {
    for (int64_t len : {100, 250, 500, 1000, 3000}) {
        b->Args({len, len});
        b->Args({len, len / 8});
    }
};

BENCHMARK_TEMPLATE(BM_LCS_Long, Char)->Apply(lcs_long_args);
BENCHMARK_TEMPLATE(BM_LCS_Long, U16Ascii)->Apply(lcs_long_args);
BENCHMARK_TEMPLATE(BM_LCS_Long, U16Wide)->Apply(lcs_long_args);
BENCHMARK_TEMPLATE(BM_LCS_Long, U16Wide300)->Apply(lcs_long_args);

#ifdef RAPIDFUZZ_SIMD
BENCHMARK_CHARSETS(BM_LCS_SIMD, 8);
BENCHMARK_CHARSETS(BM_LCS_SIMD, 16);
BENCHMARK_CHARSETS(BM_LCS_SIMD, 32);
BENCHMARK_CHARSETS(BM_LCS_SIMD, 64);
#endif

template <typename Charset>
static void BM_Indel_Long_Scalar(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    std::vector<rapidfuzz::CachedIndel<typename Charset::char_type>> scorers;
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
static void BM_Indel_Long_Multi(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    rapidfuzz::experimental::MultiIndelLong scorer(data.seq1.size());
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
static const auto indel_multi_long_args = [](auto* b) {
    for (int64_t len : {80, 130, 200, 500, 1000, 2000, 5000, 10000, 20000}) {
        b->Args({len, 0});
        b->Args({len, len / 4});
    }
};

/* small score cutoffs */
static const auto indel_multi_long_cutoff_args = [](auto* b) {
    for (int64_t len : {200, 1000, 5000})
        for (int64_t cutoff : {2, 4, 5, 8, 16, 32, 64, 100, 200})
            b->Args({len, cutoff});
};

BENCHMARK_TEMPLATE(BM_Indel_Long_Scalar, Char)->Apply(indel_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Indel_Long_Multi, Char)->Apply(indel_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_Indel_Long_Scalar, U16Wide)->Apply(indel_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Indel_Long_Multi, U16Wide)->Apply(indel_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_Indel_Long_Scalar, U16Wide300)->Apply(indel_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Indel_Long_Multi, U16Wide300)->Apply(indel_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_Indel_Long_Scalar, Char)->Apply(indel_multi_long_cutoff_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Indel_Long_Multi, Char)->Apply(indel_multi_long_cutoff_args);
#endif

BENCHMARK_MAIN();