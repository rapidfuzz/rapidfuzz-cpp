Usage
=====

Strings
-------
Every function accepts two kinds of input:

- **Sequences:** anything that provides ``begin()`` and ``end()`` (``std::string``, ``std::u32string``, ``std::vector<int>``, ...).
  They are the template parameters ``Sentence1`` and ``Sentence2`` in the reference.
- **Iterator pairs:** ``(first1, last1, first2, last2)``, available as an overload of every function.

The two sequences may have different character types.

Scores and cutoffs
------------------
- ``distance`` functions return a ``size_t`` (or a ``double`` for Jaro and Jaro-Winkler). ``similarity`` is ``maximum - distance``, where
  ``maximum`` is the largest possible distance for the lengths of the two sequences.
- ``normalized_distance`` and ``normalized_similarity`` are doubles between 0.0 and 1.0. The scorers in :doc:`reference/fuzz` use a scale from 0 to 100.
- ``score_cutoff`` is the threshold that is of interest. A distance above the cutoff is reported as ``score_cutoff + 1``, a similarity below
  it as 0. Passing a cutoff lets the implementation select a faster algorithm, so pass one whenever you only care about close matches.
- ``score_hint`` is the score you expect. It is only used to pick a faster algorithm and never changes the result, but a wrong hint costs performance.

Cached scorers
--------------
When one string is compared against many, use the ``Cached`` classes (e.g. ``CachedLevenshtein``, ``fuzz::CachedWRatio``). They preprocess the first
string once. They are immutable after construction, so one instance can be used from multiple threads.

.. code-block:: cpp

   rapidfuzz::fuzz::CachedWRatio<char> scorer(query);

   size_t best_index = 0;
   double best_score = 0;
   for (size_t i = 0; i < choices.size(); ++i) {
       double score = scorer.similarity(choices[i], best_score);
       if (score > best_score) {
           best_score = score;
           best_index = i;
       }
   }

Passing the best score so far as ``score_cutoff`` lets the scorer skip choices that cannot win.

SIMD
----
When compiled with ``RAPIDFUZZ_SIMD`` the ``experimental::Multi<Metric>`` classes (e.g. ``experimental::MultiLevenshteinShort``) compare up to
``MaxLen`` characters per string of many strings at once using SSE2, AVX2 or NEON. They are experimental, so their interface may change.
