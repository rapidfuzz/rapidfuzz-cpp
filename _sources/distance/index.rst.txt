distance
========

Header: ``<rapidfuzz/distance.hpp>``. It includes the headers of all metrics listed below.

Every metric offers the same set of free functions (``<metric>_distance``, ``<metric>_similarity``,
``<metric>_normalized_distance`` and ``<metric>_normalized_similarity``), a cached class
(``Cached<Metric>``) and, for most of them, ``<metric>_editops``. See :doc:`../usage` for the conventions they share.

.. toctree::
   :maxdepth: 1

   DamerauLevenshtein
   Hamming
   Indel
   Jaro
   JaroWinkler
   Levenshtein
   LCSseq
   OSA
   Prefix
   Postfix
   SmithWaterman

Types
-----

.. doxygengroup:: Types
   :content-only:
   :members:

Edit operations
---------------

.. doxygengroup:: EditOperations
   :content-only:
   :members:
