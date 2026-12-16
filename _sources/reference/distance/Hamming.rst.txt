Hamming
-------

.. code-block:: cpp

   #include <rapidfuzz/distance/Hamming.hpp>

The Hamming distance is the number of positions at which the corresponding characters of the two sequences differ.

Reference
^^^^^^^^^

.. doxygengroup:: Hamming
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The Hamming distance is calculated by comparing the two sequences character by character
with a time complexity of ``O(N)``. Only the common length is compared. When ``pad_`` is enabled, the remaining characters of the longer
sequence are counted as mismatches, otherwise sequences of different length raise an exception.
