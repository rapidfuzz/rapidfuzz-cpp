Jaro-Winkler
------------

.. code-block:: cpp

   #include <rapidfuzz/distance/JaroWinkler.hpp>

The Jaro-Winkler similarity extends the :doc:`Jaro` similarity with a bonus for a common prefix of up to 4 characters.
All scores are doubles between 0.0 and 1.0, so ``jaro_winkler_distance`` is identical to ``jaro_winkler_normalized_distance`` and
``jaro_winkler_similarity`` to ``jaro_winkler_normalized_similarity``.

Reference
^^^^^^^^^

.. doxygengroup:: JaroWinkler
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The Jaro-Winkler similarity is calculated on top of the :doc:`Jaro similarity <Jaro>` and
therefore uses the same optimizations.

- The common prefix (up to 4 characters) is determined first. Together with the ``prefix_weight``
  this allows to convert ``score_cutoff`` into a ``score_cutoff`` for the Jaro similarity. Since the prefix bonus is
  only applied for a Jaro similarity above 0.7, the cutoff for the Jaro similarity is never below 0.7.
  This allows the Jaro similarity to exit early more often.
