|header-image| |header-image-dark|
==================================

RapidFuzz is a header-only C++ library for comparing strings and finding the closest matches in large collections.
It is the core of the `RapidFuzz Python library <https://rapidfuzz.github.io/RapidFuzz/>`_.

Many metrics
------------
Levenshtein, Damerau-Levenshtein, OSA, Indel, LCSseq, Hamming, Jaro, Jaro-Winkler, Smith-Waterman, Prefix and Postfix, plus fuzzy ratios.
Edit operations (``Editops`` / ``Opcodes``) show exactly how two strings differ.

Fast
----
Algorithmic optimizations (bit-parallelism, banded matrices, early exits based on ``score_cutoff``) and optional SIMD.

Generic
-------
Works with any sequence that has ``begin()`` and ``end()``, or an iterator pair: ``std::string``, ``std::u32string``, ``std::vector<int>``, ...

Quickstart
----------

.. code-block:: cpp

   #include <rapidfuzz/distance.hpp>
   #include <rapidfuzz/fuzz.hpp>

   // 3
   size_t dist = rapidfuzz::levenshtein_distance("kitten", "sitting");

   // 96.5517
   double score = rapidfuzz::fuzz::ratio("this is a test", "this is a test!");

   // 100
   double sorted = rapidfuzz::fuzz::token_sort_ratio("fuzzy wuzzy was a bear", "wuzzy fuzzy was a bear");

   // edit operations
   rapidfuzz::Editops ops = rapidfuzz::levenshtein_editops("kitten", "sitting");

See :doc:`usage` for the conventions shared by all functions, and the README for installation.

.. toctree::
   :hidden:

   usage

.. toctree::
   :caption: User Guide
   :hidden:

   guides/index

.. toctree::
   :caption: API Reference
   :hidden:

   reference/index


.. toctree::
   :caption: Development
   :hidden:

   references
   GitHub Repository <https://github.com/rapidfuzz/rapidfuzz-cpp>

.. |header-image| image:: img/Logo.svg
   :class: only-light
   :alt: RapidFuzz C++
.. |header-image-dark| image:: img/LogoDark.svg
   :class: only-dark
   :alt: RapidFuzz C++
