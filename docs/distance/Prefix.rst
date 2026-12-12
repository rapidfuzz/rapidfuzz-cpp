Prefix
------

.. code-block:: cpp

   #include <rapidfuzz/distance/Prefix.hpp>

The Prefix similarity is the length of the common prefix of the two sequences. The distance is the length of the longer
sequence minus this value.

Reference
^^^^^^^^^

.. doxygengroup:: Prefix
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The implementation compares the two sequences from the start until the first
difference, which has a time complexity of ``O(N)``.
