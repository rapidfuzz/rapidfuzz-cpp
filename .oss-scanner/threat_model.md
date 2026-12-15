# Threat model: rapidfuzz-cpp

Header-only C++ library of string-similarity algorithms (Levenshtein, Indel, LCS,
OSA, Damerau-Levenshtein, Jaro/Jaro-Winkler, Hamming, Smith-Waterman, fuzz ratios,
editops). Sources are in `rapidfuzz/`. Callers typically pass untrusted strings.

## In scope (public API in `rapidfuzz/`)
- Memory-safety bugs (out-of-bounds access, use-after-free, uninitialised reads) and
  integer overflows that lead to them.
- Hangs or memory use disproportionate to the documented complexity.
- Incorrect results: wrong distances/scores/editops, or results that violate
  `score_cutoff` / `score_hint` semantics. Correctness is a core guarantee of this
  library, so these are valid reports even without a security impact.
- Inputs: any strings (any length, `char`/`wchar_t`/`uint*_t` elements), cutoffs, hints, weights.

## Supporting code (use it, but findings should be in `rapidfuzz/`)
- `rapidfuzz_reference/` is a simple, obviously-correct reference implementation: use it
  as an oracle to confirm wrong results in the optimised code. `test/` and `fuzzing/`
  show how the library is exercised; reuse them to build reproducers.
- Bugs in the reference code, tests, `bench/` or `examples/` themselves are not security
  issues, unless they show that the tests or reference expect wrong behaviour.

## Out of scope
- Documented quadratic cost on large inputs; API misuse (e.g. invalid iterators).
