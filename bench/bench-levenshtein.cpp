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
        rapidfuzz::experimental::MultiLevenshteinShort<MaxLen> scorer(seq1.size());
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

template <typename Charset>
static void BM_Levenshtein_Long_Scalar(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    std::vector<rapidfuzz::CachedLevenshtein<typename Charset::char_type>> scorers;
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
static void BM_Levenshtein_Long_Multi(benchmark::State& state)
{
    LongStrings<Charset> data(static_cast<size_t>(state.range(0)));
    size_t cutoff = get_cutoff(state);
    rapidfuzz::experimental::MultiLevenshteinLong scorer(data.seq1.size(), data.max_len);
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
static const auto levenshtein_multi_long_args = [](auto* b) {
    for (int64_t len : {80, 130, 200, 500, 1000, 2000, 5000, 10000, 20000}) {
        b->Args({len, 0});
        b->Args({len, len / 4});
    }
};

/* small score cutoffs: 0-3, 4-31, 32-64 and larger */
static const auto levenshtein_multi_long_cutoff_args = [](auto* b) {
    for (int64_t len : {200, 1000, 5000})
        for (int64_t cutoff : {2, 3, 8, 31, 32, 50, 64, 100, 200})
            b->Args({len, cutoff});
};

BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Scalar, Char)->Apply(levenshtein_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Multi, Char)->Apply(levenshtein_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Scalar, U16Wide)->Apply(levenshtein_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Multi, U16Wide)->Apply(levenshtein_multi_long_args);
#endif
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Scalar, U16Wide300)->Apply(levenshtein_multi_long_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Multi, U16Wide300)->Apply(levenshtein_multi_long_args);
#endif

BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Scalar, Char)->Apply(levenshtein_multi_long_cutoff_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Multi, Char)->Apply(levenshtein_multi_long_cutoff_args);
#endif

/* very small cutoffs on short strings, to compare with the short simd implementation */
static const auto levenshtein_multi_short_len_args = [](auto* b) {
    for (int64_t len : {8, 16, 32, 64})
        for (int64_t cutoff : {2, 3})
            b->Args({len, cutoff});
};

BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Scalar, Char)->Apply(levenshtein_multi_short_len_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Levenshtein_Long_Multi, Char)->Apply(levenshtein_multi_short_len_args);
#endif

/* MultiLevenshteinShort vs CachedLevenshtein with very small score cutoffs.
 * Similar == true: all strings are copies of one base string with 0-3 substitutions, so a large part of the
 * pairs is within the cutoff. Otherwise independent random strings are used, which are almost all rejected.
 */
template <typename Charset>
struct ShortCutoffData {
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;

    ShortCutoffData(size_t len, bool similar)
    {
        std::mt19937 engine = make_engine();
        auto variant = [&](const Str<Charset>& base, size_t edits) {
            Str<Charset> str = base;
            std::uniform_int_distribution<size_t> pos(0, str.size() - 1);
            std::uniform_int_distribution<size_t> dist(0, Charset::size - 1);
            for (size_t i = 0; i < edits; ++i)
                str[pos(engine)] = Charset::get(dist(engine));
            return str;
        };

        Str<Charset> base = generate<Charset>(engine, len);
        for (size_t i = 0; i < 64; ++i)
            seq1.push_back(similar ? variant(base, i % 4) : generate<Charset>(engine, len));
        for (size_t i = 0; i < 1000; ++i)
            seq2.push_back(similar ? variant(base, i % 4) : generate<Charset>(engine, len));
    }
};

template <typename Charset, bool Similar>
static void BM_ShortCutoff_Scalar(benchmark::State& state)
{
    ShortCutoffData<Charset> data(static_cast<size_t>(state.range(0)), Similar);
    size_t cutoff = static_cast<size_t>(state.range(1));
    std::vector<rapidfuzz::CachedLevenshtein<typename Charset::char_type>> scorers;
    for (const auto& str : data.seq1)
        scorers.emplace_back(str);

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
template <typename Charset, bool Similar, size_t MaxLen>
static void BM_ShortCutoff_Multi(benchmark::State& state)
{
    ShortCutoffData<Charset> data(MaxLen, Similar);
    size_t cutoff = static_cast<size_t>(state.range(0));
    rapidfuzz::experimental::MultiLevenshteinShort<MaxLen> scorer(data.seq1.size());
    for (const auto& str : data.seq1)
        scorer.insert(str);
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

static const auto short_cutoff_scalar_args = [](auto* b) {
    for (int64_t len : {8, 16, 32, 64})
        for (int64_t cutoff : {0, 1, 2, 3})
            b->Args({len, cutoff});
};
static const auto short_cutoff_multi_args = [](auto* b) {
    for (int64_t cutoff : {0, 1, 2, 3})
        b->Args({cutoff});
};

BENCHMARK_TEMPLATE(BM_ShortCutoff_Scalar, Char, false)->Apply(short_cutoff_scalar_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Scalar, Char, true)->Apply(short_cutoff_scalar_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, false, 8)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, false, 16)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, false, 32)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, false, 64)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, true, 8)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, true, 16)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, true, 32)->Apply(short_cutoff_multi_args);
BENCHMARK_TEMPLATE(BM_ShortCutoff_Multi, Char, true, 64)->Apply(short_cutoff_multi_args);
#endif

/* long strings that are all copies of one base string with 0-3 substitutions (all of equal length), so every
 * pair needs the full computation when the cutoff is >= its distance */
template <typename Charset>
static void BM_Similar_Scalar(benchmark::State& state)
{
    ShortCutoffData<Charset> data(static_cast<size_t>(state.range(0)), true);
    size_t cutoff = static_cast<size_t>(state.range(1));
    std::vector<rapidfuzz::CachedLevenshtein<typename Charset::char_type>> scorers;
    for (const auto& str : data.seq1)
        scorers.emplace_back(str);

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
static void BM_Similar_Multi(benchmark::State& state)
{
    ShortCutoffData<Charset> data(static_cast<size_t>(state.range(0)), true);
    size_t cutoff = static_cast<size_t>(state.range(1));
    rapidfuzz::experimental::MultiLevenshteinLong scorer(data.seq1.size(), data.seq1[0].size());
    for (const auto& str : data.seq1)
        scorer.insert(str);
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

static const auto similar_args = [](auto* b) {
    for (int64_t len : {100, 500, 2000})
        for (int64_t cutoff : {0, 1, 2, 3})
            b->Args({len, cutoff});
};
BENCHMARK_TEMPLATE(BM_Similar_Scalar, Char)->Apply(similar_args);
#ifdef RAPIDFUZZ_SIMD
BENCHMARK_TEMPLATE(BM_Similar_Multi, Char)->Apply(similar_args);
#endif

BENCHMARK_MAIN();
