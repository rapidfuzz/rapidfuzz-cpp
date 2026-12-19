Levenshtein
-----------

.. code-block:: cpp

   #include <rapidfuzz/distance/Levenshtein.hpp>

The Levenshtein distance is the minimum weighted number of insertions, deletions and substitutions required to change one sequence into the other.
This implementation supports different weights for insertion, deletion and substitution. The uniform Levenshtein distance refers to
``{1, 1, 1}`` and the Indel distance to ``{1, 1, 2}``. All other weights are referred to as generic Levenshtein distance.

Reference
^^^^^^^^^

.. doxygengroup:: Levenshtein
   :content-only:
   :members:

Examples
^^^^^^^^

Find the Levenshtein distance between two strings:

.. code-block:: cpp

   // dist is 2
   size_t dist = rapidfuzz::levenshtein_distance("lewenstein", "levenshtein");

Setting a ``score_cutoff`` allows the implementation to select a more efficient algorithm. When the distance
is larger than the cutoff, ``score_cutoff + 1`` is returned:

.. code-block:: cpp

   // dist is 2 (> 1), so score_cutoff + 1 is returned
   size_t dist = rapidfuzz::levenshtein_distance("lewenstein", "levenshtein", {1, 1, 1}, 1);

It is possible to select different weights by passing a ``LevenshteinWeightTable``:

.. code-block:: cpp

   // dist is 3
   size_t dist = rapidfuzz::levenshtein_distance("lewenstein", "levenshtein", {1, 1, 2});

The normalized similarity is calculated as ``1 - distance / maximum``, where ``maximum`` is the largest distance
possible for the lengths of the strings and the weights:

.. code-block:: cpp

   // sim is 0.8181...
   double sim = rapidfuzz::levenshtein_normalized_similarity("lewenstein", "levenshtein");

   // sim is 0.0, since the similarity is below the score_cutoff
   double sim = rapidfuzz::levenshtein_normalized_similarity("lewenstein", "levenshtein", {1, 1, 1}, 0.85);

   // sim is 0.857...
   double sim = rapidfuzz::levenshtein_normalized_similarity("lewenstein", "levenshtein", {1, 1, 2});

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
Depending on the used input parameters, different optimized implementation are used
to improve the performance. These implementations are described in the following
sections.

Uniform
~~~~~~~
The implementation for the uniform Levenshtein distance has a worst-case
performance of ``O([N/64]M)``. It uses the following optimized implementations:

- If ``score_cutoff`` is 0 the distance can be calculated using a direct comparison,
  since no difference between the strings is allowed. The time complexity of
  this algorithm is ``O(N)``.

- If ``score_cutoff`` is smaller than the length difference of the two strings the
  result can be returned directly, since at least this many insertions/deletions are required.

- A common prefix/suffix of the two compared strings does not affect
  the Levenshtein distance, so the affix is removed before calculating the
  distance.

- If ``score_cutoff`` is ≤ 3 the mbleven algorithm is used. This algorithm
  checks all possible edit operations that are possible under
  the threshold ``score_cutoff``. The time complexity of this algorithm is ``O(N)``.

- If the length of the shorter string is ≤ 64 after removing the common affix
  Hyyrös' algorithm is used, which calculates the Levenshtein distance in
  parallel. The algorithm is described by :cite:t:`2003:hyrroe`. The time complexity of this
  algorithm is ``O(N)``.

- If the band that has to be calculated is at most 64 wide (``2 * score_cutoff + 1 <= 64``)
  only the diagonal band, that can still lead to a distance of at most ``score_cutoff`` is
  calculated (Ukkonen band, :cite:t:`1985:ukkonen`). Since this fits into a single machine word
  the time complexity of this algorithm is ``O(M)``.

- If the strings are long (at least 256 characters), stored as contiguous arrays of the same character type and
  ``score_cutoff`` is small compared to their length (about 0.7% of the longer string for 1 byte characters and
  1.25% for wider characters), the diagonal transition algorithm of :cite:t:`1989:landauvishkin` is used
  (equivalent to the wavefront algorithm :cite:t:`2021:wfa`). For every number of edits it stores the furthest point
  that can be reached on each diagonal and follows matching characters directly. A forward search from the start and
  a reverse search from the end are advanced alternately until they meet, which halves the number of diagonals that
  have to be searched :cite:`2023:biwfa`. The time complexity of this algorithm is ``O(N + score_cutoff²)`` when the
  differences are spread out and ``O(N * score_cutoff)`` in the worst case.

- Otherwise a blockwise implementation of Hyyrös' algorithm is used, which calculates
  the Levenshtein distance in parallel (64 characters at a time).
  The algorithm is described by :cite:t:`2003:hyrroe`. Only the blocks inside of the Ukkonen band
  :cite:`1985:ukkonen` are calculated, which depends on ``score_cutoff``.
  The time complexity of this algorithm is ``O([min(N, score_cutoff)/64]M)``.

- The width of the band is based on ``score_cutoff`` (which never exceeds the length of the longer string).
  When a ``score_hint`` is passed that is smaller than ``score_cutoff``, the calculation starts with a band for
  a distance of ``score_hint`` (at least 31) and doubles the band until the resulting distance fits into it.
  For similar strings the runtime is then proportional to the actual distance, since the total work of the
  repeated passes stays within a constant factor of the last one. Without a ``score_hint`` no
  repeated passes are done.

- ``experimental::MultiLevenshteinShort<MaxLen>`` (requires ``RAPIDFUZZ_SIMD``) calculates the score of multiple strings in parallel
  using SIMD instructions (SSE2, AVX2, NEON), when the strings are short enough (up to 64 characters).

- ``experimental::MultiLevenshteinLong(count, longest_len)`` (requires ``RAPIDFUZZ_SIMD``) does the same for
  strings of arbitrary length using the blockwise algorithm. The strings are processed in groups of
  ``native_simd<uint64_t>::size`` strings (4 with AVX2, 2 with SSE2 / NEON), so it is fastest when the strings
  are of similar length.

- ``experimental::MultiLevenshteinSmallBand<MaxCutoff>(count, longest_len)`` (requires ``RAPIDFUZZ_SIMD``) is
  faster than ``MultiLevenshteinLong`` for small score cutoffs. ``MaxCutoff`` is the largest supported
  ``score_cutoff`` (multiplied by the insertion cost for weighted distances) and has to be 3, 7 or 15. It selects
  the width of a SIMD lane, since the band of ``2 * score_cutoff + 1`` diagonals has to fit into a lane:
  8 bit (32 strings at once with AVX2), 16 bit (16 strings) and 32 bit (8 strings). A ``score_cutoff`` has to be
  passed to every call and may not exceed ``MaxCutoff``, otherwise ``std::invalid_argument`` is thrown.
  Only uniform weights are supported.

Indel
~~~~~
The Indel distance is available as a stand alone implementation. Further details
can be found in :doc:`here <Indel>`.


Generic
~~~~~~~
- If the weight of insertions and deletions is 0, the distance is always 0.

- If the weight of a replacement is at least the sum of the weights of an insertion and a deletion,
  a replacement is never used. In this case the distance only depends on the length of the longest
  common subsequence (LCS), which is calculated using a bit-parallel algorithm (see :doc:`LCSseq <LCSseq>`):
  ``delete_weight * (len(s1) - LCS) + insert_weight * (len(s2) - LCS)``.
  For ``weights=(1,1,2)`` this is the Indel distance.

- Other weights are calculated using the algorithm by Wagner and Fischer :cite:t:`1974:WagFisch`.
  It has a time complexity of ``O(N * M)`` and a memory usage of ``O(N)``.
  When a ``score_cutoff`` is given, only the diagonal band that can still lead to a distance of at most
  ``score_cutoff`` is calculated (Ukkonen band, :cite:t:`1985:ukkonen`). Since every insertion or deletion
  moves the alignment path to a different diagonal and costs at least the corresponding weight, the width of
  the band is roughly ``score_cutoff / (insert_weight + delete_weight)`` diagonals on each side. This reduces
  the time complexity to ``O(N * score_cutoff / (insert_weight + delete_weight))``.

Editops / Opcodes
~~~~~~~~~~~~~~~~~
The alignment is recovered from the bit-vectors of Hyyrös' algorithm. When this matrix
would become large (more than 1 MiB) Hirschberg's algorithm :cite:`1975:hirschberg` is used, which splits the
second string in the middle, finds the best crossing point in the first string, and solves the two halves recursively. This reduces the memory usage
from ``O(NM/64)`` to ``O(N)``, while the time complexity stays the same.
The Ukkonen band is used for these calculations as well. When a ``score_hint`` is passed that is
small compared to the length of the strings, the distance is calculated first, so only the band
required for it has to be calculated for the alignment.
