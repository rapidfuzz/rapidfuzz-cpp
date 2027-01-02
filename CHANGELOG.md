## Changelog

## [Unreleased]

### Added
- add `experimental::MultiLCSseqLong` and `experimental::MultiIndelLong` (requires `RAPIDFUZZ_SIMD`), which calculate the LCS and the Indel distance of multiple strings of any length in parallel (up to ~5x faster than the cached scorers with AVX2 and up to ~3x with SSE2 for 1 byte characters)
- add `fuzz::experimental::MultiRatioLong`, `fuzz::experimental::MultiTokenSortRatioLong` and `fuzz::experimental::MultiQRatioLong`, which do the same for these ratios
- add `experimental::MultiLCSseqSmallBand<MaxCutoff>` and `experimental::MultiIndelSmallBand<MaxCutoff>`, which use 8, 16 or 32 bit SIMD lanes for score cutoffs up to 3, 7 or 15. They are faster than `MultiLCSseqLong` and `MultiIndelLong` for these cutoffs

## [4.3.0] - 2027-01-01

### Fixed
- Fix character truncation in Levenshtein small band kernel
  This could lead to incorrect results and out of bound writes in levenshtein_editops
- Fix inconsistent handling of char inside the algorithms.
  This could lead to incorrect results and out of bound writes in levenshtein_editops
- Fix handling when mixing int32_t and uint32_t iterators
- Fix copy construction of CachedTokenSetRatio, CachedPartialTokenSetRatio,
  CachedTokenRatio, CachedPartialTokenRatio, CachedWRatio
- fix handling for C++20 views tagged as input iterators
- Fix hash flooding in the pattern match vectors, which allowed characters above 255 to make the bit-parallel scorers up to ~100x slower
- Fix integer overflow on 32-bit platforms without SIMD, which made `partial_ratio` fall back to the slow window search for needles with 65536 or more characters
- Fix off by one in `experimental::MultiOSALong` for transpositions across 64 bit blocks, which could return wrong scores at `score_cutoff`
- Fix normalized similarities and `fuzz` ratios dropping a score exactly equal to `score_cutoff` due to floating point rounding. They are now computed with a single rounding from the integer distance

### Changed
- `experimental::MultiLevenshteinLong`, `experimental::MultiOSALong` and `experimental::MultiDamerauLevenshteinLong`
  no longer need to know the length of the longest on construction
- improve validation for invalid Opcodes/Editops
- Raw pointers are no longer accepted as a sequence, since their length is unknown and they were scanned for a zero element of any type. Use `std::string_view`, a container or an iterator pair.
  C arrays are never read past their end anymore, and only arrays of `char`, `wchar_t`, `char16_t` and `char32_t` end at their first zero element

### Performance
- `token_set_ratio` and `token_ratio` no longer take quadratic time in the number of words for inputs of the same character type

## [4.2.0] - 2026-12-27

### Performance
- Damerau Levenshtein distance uses a bit-parallel implementation (up to ~60x faster for long strings, up to ~100x for short ones). It works on 64 characters at a time and only calculates the blocks inside of an Ukkonen band when a score_cutoff is passed

### Added
- add `experimental::MultiDamerauLevenshtein<MaxLen>` (requires `RAPIDFUZZ_SIMD`), which calculates the Damerau Levenshtein distance of multiple strings up to 64 characters in parallel
- add `experimental::MultiDamerauLevenshteinLong` (requires `RAPIDFUZZ_SIMD`), which does the same for longer strings
- add `experimental::MultiLevenshteinSmallBand<MaxCutoff>`, which uses 8, 16 or 32 bit SIMD lanes for score cutoffs up to 3, 7 or 15. It is faster than `MultiLevenshteinLong` for these cutoffs

## [4.1.0] - 2026-12-17
### Performance
- add optimization to MultiLevenshteinLong and MultiOSALong for small bands

## [4.0.0] - 2026-12-17
### Removed
- remove `editops_apply_str`, `editops_apply_vec`, `opcodes_apply_str` and `opcodes_apply_vec`. Use `Editops::apply` / `Opcodes::apply` instead, e.g. `ops.apply<std::string>(s1, s2)` instead of `editops_apply_str<char>(ops, s1, s2)`

### Added
- add Smith Waterman algorithm
- add `osa_editops`, which returns an optimal alignment including transpositions (based on the bitparallel OSA algorithm, the alignment recovery of Hyyrö and Hirschbergs algorithm)
- add `damerau_levenshtein_editops`, which returns an optimal alignment including transpositions in linear space (based on LS_TRACE2 from Zhao and Sahni)
- add `Editops::apply` and `Opcodes::apply`, which apply the operations to a sequence and return the result as the requested container (e.g. `ops.apply<std::string>(s1, s2)`)

### Changed
- add Transpositions to Editops and Opcodes
- ``levenshtein_editops`` now supports weights

### Fixed
- fix results exactly at `score_cutoff` being dropped due to rounding when converting the cutoff between scales
- fix ukkonen band in LCSseq
- fix out of bounds access in `CachedLevenshtein::distance` when `score_hint` was smaller than the length difference of the two strings
- `Editops`/`Opcodes` apply now throws `std::out_of_range` instead of reading/writing out of bounds when manually created operations do not fit the passed strings

### Performance
- use hirschbergs algorithm for `lcs_seq_editops` / `indel_editops`, which reduces the memory usage and is significantly faster for long strings that are similar
- implement ukkonen band for unrestricted damerau levenshtein
- implement ukkonen band for general levenshtein
- the multi string scorers (`MultiLevenshtein`, `MultiOSA`, `MultiLCSseq`, `MultiIndel`, `MultiJaro`, `MultiJaroWinkler` and the fuzz scorers based on them) skip strings whose length can not reach the `score_cutoff` for any of the inserted strings
- implement ukkonen band for optimal string alignment
- `Levenshtein` with weights where a replacement is at least as expensive as an insertion plus a deletion
  (e.g. `(1, 2, 3)`) is now calculated using the LCS even when the insertion and deletion weights differ.
- add simd optimized prefix/suffix removal
- use the O(ND) algorithm of Myers for `Indel` / `LCSseq` and the diagonal transition algorithm of Landau and
  Vishkin for the uniform `Levenshtein` distance (both bidirectional), when `score_cutoff` is small compared to
  the length of long strings. This is significantly faster for long strings that are similar
- `Indel` calculated the LCS using a `score_cutoff` that was twice as loose as required,
  which doubled the width of the calculated band
- improved handling for score hints in ``levenshtein_editops``

## [3.4.0] - 2026-12-09
### Fixed
- fixed negative shift in levenshtein causing undefined behavior
- fixed strict aliasing in simd vectors

### Performance
- improve performance for non char string types
- added simd backend for arm neon
- use semi local lcs for partial ratio which has O(N²) instead of O(N³) runtime

## [3.3.5] - 2026-11-26
### Fixed
- fixed some issues with score cutoff calculation for Jaro/JaroWinkler

## [3.3.4] - 2026-08-29
### Fixed
- fixed potential out of bound access inside Editops::remove_subsequence
- add some missing includes

## [3.3.3] - 2025-08-27
### Fixed
- fixed WRatio for a length ratio of exactly 8.0

## [3.3.2] - 2025-02-11
### Fixed
- fixed compilation with old msvc versions that don't properly support if constexpr

## [3.3.1] - 2025-01-22
### Fixed
- fixed tests not building with catch2 versions >= 3.0

## [3.3.0] - 2025-01-18
### Changed
- add C++11 and C++14 support

## [3.2.0] - 2024-12-17
### Performance
- improve calculation of min score inside partial_ratio so it can skip more alignments

## [3.1.1] - 2024-10-24
### Fixed
- Fixed incorrect score calculation for SIMD implementations of Levenshtein and OSA on 32 bit systems

## [3.1.0] - 024-10-24
### Changed
- split `editops_apply`/`opcodes_apply` into `*_apply_str` and `*_apply_vec`. This avoids the instantiation of
  std::basic_string for unsupported types.

## [3.0.5] - 2024-07-02
### Fixed
- the editops implementation didn't properly account for some cells in the Levenshtein matrix.
  This could lead both to incorrect results and crashes.

## [3.0.4] - 2023-04-07
### Fixed
- fix tagged version

## [3.0.3] - 2023-04-06
### Fixed
- fix potentially incorrect results of JaroWinkler when using high prefix weights

## [3.0.2] - 2023-03-04
### Fixed
- fix assert leading to compilation failures

## [3.0.1] - 2023-03-03
### Fixed
- fix doxygen warnings

## [3.0.0] - 2023-12-26
### Performance
- add banded implementation of LCS / Indel. This improves the runtime from `O((|s1|/64) * |s2|)` to `O((score_cutoff/64) * |s2|)`

### Changed
- changed many types in the interface from int64_t to size_t, since they can't be negative.

### Fixed
- fix incorrect transposition calculation in simd implementation of Jaro similarity
- use posix_memalign on android

## [2.2.3] - 2023-11-02
### Fixed
- use _mm_malloc/_mm_free on macOS if aligned_alloc is unsupported

## [2.2.2] - 2023-10-31
### Fixed
- fix compilation failure on macOS

## [2.2.1] - 2023-10-31
### Fixed
- fix wraparound issue in simd implementation of Jaro and Jaro Winkler

## [2.2.0] - 2023-10-30
#### Performance
- improve performance of simd implementation for LCS and Indel by up to 50%
- improve performance of simd implementation for Jaro and Jaro Winkler
- improve performance of Jaro and Jaro Winkler for long sequences

## [2.1.1] - 2023-10-08
### Fixed
- fix edge case in new simd implementation of Jaro and Jaro Winkler

## [2.1.0] - 2023-10-08
### Changed
- add support for bidirectional iterators
- add experimental simd implementation for Jaro and Jaro Winkler

### [2.0.0] - 2023-06-02
#### Changed
- added argument ``pad`` to Hamming distance. This controls whether sequences of different
  length should be padded or lead to a `std::invalid_argument` exception.
- improve behaviour when including the project as cmake sub project

### [1.11.3] - 2023-04-18
#### Fixed
- add missing include leading to build failures on gcc 13

### [1.11.2] - 2023-04-17
#### Fixed
- fix handling of `score_cutoff > 1.0` in `Jaro` and `JaroWinkler`

### [1.11.1] - 2023-04-16
#### Fixed
- fix division by zero in simd implementation of normalized string metrics, when comparing empty strings

### [1.11.0] - 2023-04-16
#### Changed
- allow the usage of hamming for different string lengths. Length differences are handled as
  insertions / deletions

#### Fixed
- fix some floating point comparisions in the test suite

### [1.10.4] - 2022-12-14
#### Changed
- Linters are now disabled in test builds by default and can be enabled using `RAPIDFUZZ_ENABLE_LINTERS`

### [1.10.3] - 2022-12-13
#### Fixed
- fix warning about `project_options` when building the test suite with `cmake>=3.24`

### [1.10.2] - 2022-12-01
#### Fixed
- `fuzz::partial_ratio` was not always symmetric when `len(s1) == len(s2)`
- fix undefined behavior in experimental SIMD implementaton

### [1.10.1] - 2022-11-02
#### Fixed
- fix broken sse2 support

### [1.10.0] - 2022-10-29
#### Fixed
- fix bug in `Levenshtein.editops` leading to crashes when used with `score_hint`

#### Changed
- add `score_hint` argument to cached implementations
- add `score_hint` argument to Levenshtein functions

### [1.9.0] - 2022-10-22
#### Added
- added `Prefix`/`Postfix` similarity

### [1.8.0] - 2022-10-02
#### Fixed
- fixed incorrect score_cutoff handling in `lcs_seq_distance`

#### Added
- added experimental simd support for `ratio`/`Levenshtein`/`LCSseq`/`Indel`
- add Jaro and JaroWinkler

### [1.7.0] - 2022-09-18
#### Added
- add editops to hamming distance

#### Performance
- strip common affix in osa distance

### [1.6.0] - 2022-09-16
#### Added
- add optimal string alignment (OSA) alignment

### [1.5.0] - 2022-09-11
#### Fix
- `fuzz::partial_ratio` did not find the optimal alignment in some edge cases

#### Performance
- improve performance of `fuzz::partial_ratio`

### [1.4.1] - 2022-09-11
#### Fixed
- fix type mismatch error

### [1.4.0] - 2022-09-10
#### Performance
- improve performance of Levenshtein distance/editops calculation for long
  sequences when providing a `score_cutoff`/`score_hint`

### [1.3.0] - 2022-09-03
#### Performance
- improve performance of Levenshtein distance
  - improve performance when `score_cutoff = 1`
  - improve performance for long sequences when `3 < score_cutoff < 32`
- improve performance of Levenshtein editops

#### Fixed
- fix incorrect results of partial_ratio for long needles

### [1.2.0] - 2022-08-20
#### Added
- added damerau levenshtein implementation
  - Not API stable yet, since it will be extended with weights in a future version

### [1.1.1] - 2022-07-29
#### Performance
- improve performance for banded Levenshtein implementation

### [1.1.0] - 2022-07-29
#### Fixed
- fix banded Levenshtein implementation

#### Changed
- implement Hirschbergs algorithms to reduce memory usage of
  levenshtein_editops

### [1.0.5] - 2022-07-23
#### Fixed
- fix opcode conversion for empty source sequence

### [1.0.4] - 2022-06-29
#### Fixed
- fix implementation of hamming_normalized_similarity
- fix implementation of CachedLCSseq::distance

### [1.0.3] - 2022-06-24
#### Fixed
- fix integer wraparound in partial_ratio/partial_ratio_alignment

### [1.0.2] - 2022-06-11
#### Fixed
- fix unlimited recursion in CachedLCSseq::similarity
- reduce compiler warnings

### [1.0.1] - 2022-04-16
#### Fixed
- fix undefined behavior in sorted_split incrementing iterator past the end
- fix use after free in editops calculation
- reduce compiler warnings

### [1.0.1] - 2022-04-16
#### Added
- added LCSseq (longest common subsequence) implementation

#### Fixed
- reduced compiler warnings
- consider float imprecision in score_cutoff
- fix incorrect score_cutoff handling in token_set_ratio and token_ratio
- fix template deduction guides on MSVC
