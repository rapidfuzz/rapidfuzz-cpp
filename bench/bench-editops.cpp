#include "bench_common.hpp"
#include <benchmark/benchmark.h>
#include <rapidfuzz/distance/DamerauLevenshtein.hpp>
#include <rapidfuzz/distance/Indel.hpp>
#include <rapidfuzz/distance/Levenshtein.hpp>
#include <string>
#include <vector>

/* alignment of similar (similar = true, about 5% replaced) or random strings, for comparison with the
 * editops of the other metrics. Arg(0) = length */
enum class EditopsAlgo { DamerauLevenshtein, Levenshtein, Indel };

template <typename Charset, EditopsAlgo Algo, bool Similar>
static void BM_Editops(benchmark::State& state)
{
    size_t len = static_cast<size_t>(state.range(0));
    std::mt19937 engine = make_engine();
    std::vector<Str<Charset>> seq1;
    std::vector<Str<Charset>> seq2;
    for (int i = 0; i < 8; i++) {
        seq1.push_back(generate<Charset>(engine, len));
        seq2.push_back(Similar ? mutate<Charset>(engine, seq1.back()) : generate<Charset>(engine, len));
    }

    size_t num = 0;
    for (auto _ : state) {
        for (size_t i = 0; i < seq1.size(); ++i) {
            if (Algo == EditopsAlgo::DamerauLevenshtein)
                benchmark::DoNotOptimize(rapidfuzz::damerau_levenshtein_editops(seq1[i], seq2[i]));
            else if (Algo == EditopsAlgo::Levenshtein)
                benchmark::DoNotOptimize(rapidfuzz::levenshtein_editops(seq1[i], seq2[i]));
            else
                benchmark::DoNotOptimize(rapidfuzz::indel_editops(seq1[i], seq2[i]));
        }
        num += seq1.size();
    }

    state.counters["Rate"] = benchmark::Counter(static_cast<double>(num), benchmark::Counter::kIsRate);
    state.counters["InvRate"] = benchmark::Counter(static_cast<double>(num),
                                                   benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}

#define EDITOPS_BENCH(Similar, ...)                                                                          \
    BENCHMARK_TEMPLATE(BM_Editops, Char, EditopsAlgo::DamerauLevenshtein, Similar) __VA_ARGS__;              \
    BENCHMARK_TEMPLATE(BM_Editops, Char, EditopsAlgo::Levenshtein, Similar) __VA_ARGS__;                     \
    BENCHMARK_TEMPLATE(BM_Editops, Char, EditopsAlgo::Indel, Similar) __VA_ARGS__
EDITOPS_BENCH(true, ->Arg(250)->Arg(1000)->Arg(3000));
EDITOPS_BENCH(false, ->Arg(250)->Arg(1000));

BENCHMARK_MAIN();
