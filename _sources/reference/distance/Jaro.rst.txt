Jaro
----

.. code-block:: cpp

   #include <rapidfuzz/distance/Jaro.hpp>

The Jaro similarity is a normalized similarity between 0.0 and 1.0 based on the number of matching characters and transpositions between them.
All scores are doubles between 0.0 and 1.0, so ``jaro_distance`` is identical to ``jaro_normalized_distance`` and ``jaro_similarity`` to ``jaro_normalized_similarity``.

Reference
^^^^^^^^^

.. doxygengroup:: Jaro
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The Jaro similarity :cite:`1989:jaro` is calculated with a worst-case performance of ``O([N/64]M)``.

- If the length difference of the two strings makes it impossible to reach ``score_cutoff``, the
  result is returned directly.

- A common prefix of the two strings is always matching and never causes transpositions,
  so it is removed before calculating the similarity.

- The characters of the two strings that match within the allowed distance are flagged using bit-parallel
  operations on a bit mask of every character of the first string. Strings of up to 64 characters
  only require a single machine word, longer strings use a blockwise implementation.

- After flagging the characters, the number of matches is compared with ``score_cutoff``. This
  allows to skip the counting of transpositions when the similarity can not reach ``score_cutoff`` anymore.

- ``experimental::MultiJaroShort<MaxLen>`` (requires ``RAPIDFUZZ_SIMD``) calculates the score of multiple strings in parallel
  using SIMD instructions (SSE2, AVX2, NEON), when the strings are short enough (up to 64 characters).
