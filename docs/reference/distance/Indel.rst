Indel
-----

.. code-block:: cpp

   #include <rapidfuzz/distance/Indel.hpp>

The Indel distance is the minimum number of insertions and deletions required to change one sequence into the other.
It is the Levenshtein distance with a substitution weight of 2, and is calculated as ``len(s1) + len(s2) - 2 * LCS(s1, s2)``.

Reference
^^^^^^^^^

.. doxygengroup:: Indel
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The Indel distance is ``len(s1) + len(s2) - 2 * LCS(s1, s2)``. It is calculated using the
implementation of the longest common subsequence, with ``score_cutoff`` and ``score_hint`` converted to
the corresponding LCS values. All optimizations are described in the notes of :doc:`LCSseq <LCSseq>`.
The worst-case performance is ``O([N/64]M)``.

``experimental::MultiIndelShort<MaxLen>``, ``experimental::MultiIndelLong`` and
``experimental::MultiIndelSmallBand<MaxCutoff>`` (all require ``RAPIDFUZZ_SIMD``) calculate the distance of multiple
strings in parallel. ``MaxCutoff`` is the largest supported ``score_cutoff`` of the Indel distance (3, 7 or 15).
