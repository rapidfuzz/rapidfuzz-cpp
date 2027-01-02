Longest Common Subsequence
--------------------------

.. code-block:: cpp

   #include <rapidfuzz/distance/LCSseq.hpp>

The longest common subsequence (LCS) is the longest sequence of characters that occurs in both sequences in the same order, but not necessarily contiguously.
The distance is ``max(len(s1), len(s2)) - LCS`` and the similarity is the length of the LCS.

Reference
^^^^^^^^^

.. doxygengroup:: LCSseq
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The worst-case performance is ``O([N/64]M)``. Depending on the used input parameters,
different optimized implementations are used:

- If the ``score_cutoff`` only allows strings that are identical (or, for strings of the same
  length, differ by a single character) the similarity can be calculated using a direct comparison.
  The time complexity of this algorithm is ``O(N)``.

- If the ``score_cutoff`` is larger than the length of one of the strings, or the allowed number of
  insertions/deletions is smaller than the length difference, the result can be returned directly.

- A common prefix/suffix of the two compared strings is part of the LCS, so the affix is removed
  before calculating the similarity.

- If at most 4 insertions/deletions are allowed by ``score_cutoff`` the mbleven algorithm is used.
  This algorithm checks all possible edit operations that are possible under the threshold.
  The time complexity of this algorithm is ``O(N)``.

- If the length of the shorter string is ≤ 64 after removing the common affix
  Hyyrös' LCS algorithm is used, which calculates the LCS in parallel. The algorithm is described by
  :cite:t:`2004:hyrroe`. The time complexity of this algorithm is ``O(N)``.

- If the strings are long (at least 256 characters), stored as contiguous arrays of the same character type and the
  number of insertions/deletions allowed by ``score_cutoff`` is small compared to their length (about 2.5% of the
  longer string for 1 byte characters and 4% for wider characters), the O(ND) algorithm of :cite:t:`1986:myers` is used.
  For every number of insertions/deletions it stores the furthest point that can be reached on each diagonal and
  follows matching characters directly. A forward search from the start and a reverse search from the end are
  advanced alternately until they overlap, which halves the number of diagonals that have to be searched.
  The time complexity of this algorithm is ``O(N + D²)`` when the differences are spread out and ``O(N * D)`` in the worst
  case, where ``D`` is the number of insertions/deletions.

- Otherwise a blockwise implementation of this algorithm is used (64 characters at a time).
  When ``score_cutoff`` is large only the blocks inside of the Ukkonen band :cite:`1985:ukkonen` are calculated.
  The time complexity of this algorithm is ``O([N/64]M)``.

- ``experimental::MultiLCSseqShort<MaxLen>`` (requires ``RAPIDFUZZ_SIMD``) calculates the score of multiple strings in parallel
  using SIMD instructions (SSE2, AVX2, NEON), when the strings are short enough (up to 64 characters).

- ``experimental::MultiLCSseqLong(count)`` (requires ``RAPIDFUZZ_SIMD``) does the same for
  strings of arbitrary length using a blockwise algorithm with an Ukkonen band. SIMD instructions have no carry flag,
  so only 63 characters are stored per 64 bit word and the remaining bit receives the carry. Four characters of the
  second string are processed per pass over the blocks, which saves most of the loads and stores. The strings are
  processed in groups of ``native_simd<uint64_t>::size`` strings (4 with AVX2, 2 with SSE2 / NEON), so it is fastest
  when the strings are of similar length. When the band has at most 63 diagonals it is stored in a single word per
  string, which moves along the strings, and the calculation stops as soon as none of the strings of a group can
  reach ``score_cutoff`` anymore.

- ``experimental::MultiLCSseqSmallBand<MaxCutoff>(count, longest_len)`` (requires ``RAPIDFUZZ_SIMD``) is
  faster than ``MultiLCSseqLong`` for small score cutoffs. ``MaxCutoff`` is the largest supported
  ``score_cutoff`` of the distance and has to be 3, 7 or 15. It selects the width of a SIMD lane, since the band of
  ``2 * score_cutoff + 1`` diagonals has to fit into a lane: 8 bit (32 strings at once with AVX2), 16 bit
  (16 strings) and 32 bit (8 strings). A ``score_cutoff`` has to be passed to every call and may not exceed
  ``MaxCutoff``, otherwise ``std::invalid_argument`` is thrown. For strings with about 1000 characters or more
  ``CachedLCSseq`` can still be faster, when most of them are similar enough for the mbleven algorithm.

Editops / Opcodes
~~~~~~~~~~~~~~~~~
The alignment is calculated using Hirschberg's algorithm :cite:`1975:hirschberg` on top of the
bit-parallel LCS. This reduces the memory usage from ``O(NM/64)`` to ``O(N)``. A ``score_hint`` that is small
compared to the length of the strings is used to restrict the calculation to an Ukkonen band.
