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
The implementation is based on the linear space algorithm by Zhao and Sahni :cite:t:`2020:zhaosahni`.
It has a worst-case time complexity of ``O(NM)`` and a memory usage of ``O(N + M)``.

- If ``score_cutoff`` is smaller than the length difference of the two strings the result
  can be returned directly.

- A common prefix/suffix of the two compared strings does not affect the distance,
  so the affix is removed before calculating the distance.

- Only the cells of the matrix inside of an Ukkonen band :cite:`1985:ukkonen` are calculated.
  The distance never exceeds the length of the longer string, so the band is already restricted without a
  ``score_cutoff``, which skips the two corners of the matrix. A smaller ``score_cutoff`` narrows the band
  further, so the time complexity becomes ``O(score_cutoff * M)``.

- Depending on the length of the strings the matrix is stored using 16, 32 or 64 bit integers,
  which improves the cache efficiency.

Editops / Opcodes
~~~~~~~~~~~~~~~~~
The alignment is calculated using the LS_TRACE2 variant of the algorithm :cite:`2020:zhaosahni`.
It is a divide and conquer approach similar to Hirschberg's algorithm :cite:`1975:hirschberg`,
which splits the second string in the middle. Transpositions crossing the split are handled separately.
The memory usage is linear.
