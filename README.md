<h1 align="center">
<img src="https://raw.githubusercontent.com/rapidfuzz/RapidFuzz/main/docs/img/Logo.svg?sanitize=true#gh-light-mode-only" alt="RapidFuzz" width="400">
<img src="https://raw.githubusercontent.com/rapidfuzz/RapidFuzz/main/docs/img/LogoDark.svg?sanitize=true#gh-dark-mode-only" alt="RapidFuzz" width="400">
</h1>
<h4 align="center">Fuzzy string matching and edit distances for C++</h4>

<p align="center">
  <a href="https://github.com/rapidfuzz/rapidfuzz-cpp/actions">
    <img src="https://github.com/rapidfuzz/rapidfuzz-cpp/workflows/CMake/badge.svg"
         alt="Continuous Integration">
  </a>
  <a href="https://rapidfuzz.github.io/rapidfuzz-cpp">
    <img src="https://img.shields.io/badge/-documentation-blue"
         alt="Documentation">
  </a>
  <a href="https://github.com/sponsors/maxbachmann">
    <img src="https://img.shields.io/badge/sponsor-%E2%99%A5-ea4aaa?logo=github-sponsors"
         alt="Sponsor">
  </a>
</p>

<p align="center">
  <a href="#why-rapidfuzz">Why RapidFuzz</a> •
  <a href="#installation">Installation</a> •
  <a href="#quickstart">Quickstart</a> •
  <a href="https://rapidfuzz.github.io/rapidfuzz-cpp">Documentation</a>
</p>

---

## Why RapidFuzz

RapidFuzz is a header-only C++ library for comparing strings and finding the closest matches in large collections.

- **Many metrics:** Levenshtein, Damerau-Levenshtein, OSA, Indel, LCSseq, Hamming, Jaro and Jaro-Winkler, plus fuzzy ratios
- **Edit operations:** extract editops / opcodes to see exactly how two strings differ
- **Built for many comparisons:** cached scorers preprocess a string once and reuse it for every comparison
- **Fast:** algorithmic optimizations and SIMD
- **Easy to integrate:** header-only, C++11, no dependencies

This is the C++ library behind the [Python package](https://github.com/rapidfuzz/RapidFuzz), which adds batch functions and multithreading on top.

## Installation

RapidFuzz is a CMake project. The simplest way to use it is `FetchContent`:

```cmake
include(FetchContent)
FetchContent_Declare(rapidfuzz
  GIT_REPOSITORY https://github.com/rapidfuzz/rapidfuzz-cpp.git
  GIT_TAG v3.4.0)
FetchContent_MakeAvailable(rapidfuzz)

add_executable(foo main.cpp)
target_link_libraries(foo PRIVATE rapidfuzz::rapidfuzz)
```

<details>
<summary>Other ways to integrate it</summary>

**Install it**, then use `find_package`:

```bash
git clone https://github.com/rapidfuzz/rapidfuzz-cpp.git
cd rapidfuzz-cpp
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
cmake --build . --target install
```

```cmake
find_package(rapidfuzz REQUIRED)
add_executable(foo main.cpp)
target_link_libraries(foo rapidfuzz::rapidfuzz)
```

**Add it as a git submodule**:

```bash
git submodule add https://github.com/rapidfuzz/rapidfuzz-cpp.git 3rdparty/RapidFuzz
```

```cmake
add_subdirectory(3rdparty/RapidFuzz)
add_executable(foo main.cpp)
target_link_libraries(foo rapidfuzz::rapidfuzz)
```

**CMake options**

| Option | Default | Description |
| --- | --- | --- |
| `RAPIDFUZZ_INSTALL` | `ON` standalone, `OFF` as a subproject | Install the library. Turn it on if your project exports a CMake target that depends on RapidFuzz, or includes its headers publicly. |
| `RAPIDFUZZ_BUILD_TESTING` | `OFF` | Build the tests (requires [Catch2](https://github.com/catchorg/Catch2)) |
| `RAPIDFUZZ_BUILD_BENCHMARKS` | `OFF` | Build the benchmarks (requires [Google Benchmark](https://github.com/google/benchmark)) |

</details>

## Quickstart

### Compare two strings

```cpp
#include <rapidfuzz/distance.hpp>
#include <rapidfuzz/fuzz.hpp>

// 3
size_t dist = rapidfuzz::levenshtein_distance("kitten", "sitting");

// 96.5517
double score = rapidfuzz::fuzz::ratio("this is a test", "this is a test!");

// 100
double sorted = rapidfuzz::fuzz::token_sort_ratio("fuzzy wuzzy was a bear", "wuzzy fuzzy was a bear");
```

Strings can be anything with `begin()` and `end()` (`std::string`, `std::u32string`, `std::vector<int>`, ...) or an iterator pair.

### Find the best match in a list

When comparing one string against many, use the cached scorers. They preprocess the query once. Passing the best score so far as the cutoff lets the scorer skip choices that cannot win:

```cpp
#include <rapidfuzz/fuzz.hpp>

std::vector<std::string> choices = {"Atlanta Falcons", "New York Jets", "New York Giants", "Dallas Cowboys"};
std::string query = "cowboys";

rapidfuzz::fuzz::CachedWRatio<char> scorer(query);

size_t best_index = 0;
double best_score = 0;
for (size_t i = 0; i < choices.size(); ++i) {
    double score = scorer.similarity(choices[i], best_score);
    if (score > best_score) {
        best_score = score;
        best_index = i;
    }
}
// choices[best_index] is "Dallas Cowboys", best_score is 83.0769
```

The scorers are safe to call from multiple threads, so the loop can run in parallel, for example with OpenMP:

```cpp
std::vector<double> scores(choices.size());

#pragma omp parallel for
for (size_t i = 0; i < choices.size(); ++i)
    scores[i] = scorer.similarity(choices[i]);
```

### Edit operations

```cpp
#include <rapidfuzz/distance.hpp>

rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops("kitten", "sitting");
// ops.size() == 3
```

### Where to go next

| Header | Contents |
| --- | --- |
| [`rapidfuzz/fuzz.hpp`](https://rapidfuzz.github.io/rapidfuzz-cpp/fuzz.html) | Fuzzy ratios (`ratio`, `partial_ratio`, `token_sort_ratio`, `WRatio`, ...) and their cached versions |
| [`rapidfuzz/distance.hpp`](https://rapidfuzz.github.io/rapidfuzz-cpp/distance/index.html) | Levenshtein, Damerau-Levenshtein, OSA, Indel, LCSseq, Hamming, Jaro, Jaro-Winkler, Smith-Waterman, Prefix and Postfix: distances, similarities and edit operations, each with a cached version |

The full API is described in the [documentation](https://rapidfuzz.github.io/rapidfuzz-cpp).

## Support the project

RapidFuzz is maintained in spare time. If it saves you time or runs in your production systems, sponsoring helps pay for bug fixes, reviews, releases and new features.

- [GitHub Sponsors](https://github.com/sponsors/maxbachmann) (monthly or one-time)
- [PayPal](https://www.paypal.com/donate/?hosted_button_id=VGWQBBD5CTWJU)

Companies that depend on RapidFuzz are especially welcome to sponsor.
