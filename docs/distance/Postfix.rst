Postfix
-------

.. code-block:: cpp

   #include <rapidfuzz/distance/Postfix.hpp>

The Postfix similarity is the length of the common suffix of the two sequences. The distance is the length of the longer
sequence minus this value.

Reference
^^^^^^^^^

.. doxygengroup:: Postfix
   :content-only:
   :members:

Implementation Notes
^^^^^^^^^^^^^^^^^^^^
The implementation compares the two sequences from the end until the first
difference, which has a time complexity of ``O(N)``.
