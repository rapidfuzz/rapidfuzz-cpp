Damerau Levenshtein
-------------------

.. code-block:: cpp

   #include <rapidfuzz/distance/DamerauLevenshtein.hpp>

The Damerau Levenshtein distance is the minimum number of insertions, deletions, substitutions and transpositions of adjacent characters
required to change one sequence into the other. In contrast to :doc:`OSA` a substring may be edited more than once.

Reference
^^^^^^^^^

.. doxygengroup:: DamerauLevenshtein
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
- If ``score_cutoff`` is smaller than the length difference of the two strings the result
  can be returned directly.

- A common prefix/suffix of the two compared strings does not affect the distance,
  so the affix is removed before calculating the distance.

- The distance is calculated with a bit-parallel algorithm, which extends the algorithm of Hyyroe
  for the OSA distance :cite:`2003:hyrroe` to transpositions with insertions / deletions in between.
  The algorithm is described by :cite:t:`2026:vesalainen`.
  It processes 64 characters of the shorter string at a time, so the time complexity is ``O(N * M / 64)``.

- If ``score_cutoff`` is small compared to the length of the strings the algorithm by Zhao and Sahni
  :cite:t:`2020:zhaosahni` is used instead. It has a time complexity of ``O(score_cutoff * M)`` and a memory usage
  of ``O(N + M)``. Only the cells of the matrix inside of an Ukkonen band :cite:`1985:ukkonen` are calculated
  and the matrix is stored using 16, 32 or 64 bit integers depending on the length of the strings.

- ``experimental::MultiDamerauLevenshtein<MaxLen>`` (requires ``RAPIDFUZZ_SIMD``) calculates the score of multiple
  strings in parallel using SIMD instructions (SSE2, AVX2, NEON), when the strings are short enough
  (up to 64 characters).

Editops / Opcodes
~~~~~~~~~~~~~~~~~
The alignment is calculated using the LS_TRACE2 variant of the algorithm :cite:`2020:zhaosahni`.
It is a divide and conquer approach similar to Hirschberg's algorithm :cite:`1975:hirschberg`,
which splits the second string in the middle. Transpositions crossing the split are handled separately.
The memory usage is linear.
