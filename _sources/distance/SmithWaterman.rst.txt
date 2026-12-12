Smith-Waterman
--------------

.. code-block:: cpp

   #include <rapidfuzz/distance/SmithWaterman.hpp>

The Smith-Waterman algorithm :cite:`smith_waterman_1981` calculates the score of the best local alignment of two sequences.
A local alignment aligns a part of each sequence, so both of them can start and end with characters that are not aligned.

Reference
^^^^^^^^^

.. doxygengroup:: SmithWaterman
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The score is calculated with a time complexity of ``O(N * M)`` and a memory usage of ``O(N)``, since only the last row of the matrix is stored.
Calculating the alignment additionally stores for each position where the alignment that ends there started, so it still only requires ``O(N)`` memory.

The distance and the normalized functions use the score of an alignment that matches all of the shorter sequence as maximum, which is
``weights.match * min(len1, len2)``. So a sequence that is part of the other one has a normalized similarity of 1.0. When exactly one of the
sequences is empty the maximum is ``weights.match``, so their normalized similarity is 0.0 like for the other metrics.
