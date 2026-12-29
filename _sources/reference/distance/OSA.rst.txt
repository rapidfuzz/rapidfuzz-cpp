Optimal String Alignment (OSA)
------------------------------

.. code-block:: cpp

   #include <rapidfuzz/distance/OSA.hpp>

The optimal string alignment distance is the minimum number of insertions, deletions, substitutions and transpositions of adjacent
characters required to change one sequence into the other, where no substring is edited more than once. It is the restricted variant of the
:doc:`DamerauLevenshtein` distance.

Reference
^^^^^^^^^

.. doxygengroup:: OSA
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The implementation has a worst-case performance of ``O([N/64]M)`` and a memory usage of ``O(N)``.
With a ``score_cutoff`` the time complexity improves to ``O([score_cutoff/64]M)``.

- A common prefix/suffix of the two compared strings does not affect the distance,
  so the affix is removed before calculating the distance.

- If the length of the shorter string is < 64 after removing the common affix
  the extension of Hyyrös' algorithm for transpositions is used, which calculates the distance
  in parallel. The algorithm is described by :cite:t:`2003:hyrroe`.
  The time complexity of this algorithm is ``O(N)``.

- If ``score_cutoff`` is smaller than the length difference of the two strings the result
  can be returned directly.

- Otherwise a blockwise implementation of this algorithm is used (64 characters at a time).
  Only the blocks inside of an Ukkonen band :cite:`1985:ukkonen` are calculated, so a smaller
  ``score_cutoff`` skips more of the matrix. If ``2 * score_cutoff + 1 <= 64`` the band fits into a single
  64 bit word, which is moved along the diagonal, so the time complexity becomes ``O(M)``.

- ``experimental::MultiOSAShort<MaxLen>`` (requires ``RAPIDFUZZ_SIMD``) calculates the score of multiple strings in parallel
  using SIMD instructions (SSE2, AVX2, NEON), when the strings are short enough (up to 64 characters).

- ``experimental::MultiOSALong(count, longest_len)`` (requires ``RAPIDFUZZ_SIMD``) does the same for
  strings of arbitrary length using the blockwise algorithm. The strings are processed in groups of
  ``native_simd<uint64_t>::size`` strings (4 with AVX2, 2 with SSE2 / NEON), so it is fastest when the strings
  are of similar length.

Editops / Opcodes
~~~~~~~~~~~~~~~~~
The alignment is calculated using Hirschberg's algorithm :cite:`1975:hirschberg` on top of the
bit-parallel LCS. This reduces the memory usage from ``O(NM/64)`` to ``O(N)``. A ``score_hint`` that is small
compared to the length of the strings is used to restrict the calculation to an Ukkonen band.
