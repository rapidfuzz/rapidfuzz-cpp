Sequences and characters
========================

All algorithms are generic over the input sequence. They accept any container with ``begin()`` and ``end()``
(``std::string``, ``std::u32string``, ``std::vector<int>``, ...), a pair of iterators, or a C array.
Arrays of ``char``, ``wchar_t``, ``char16_t``, ``char32_t`` (e.g. string literals) end at their first zero
element, all other arrays are used completely. No array is read past its last element. Raw pointers do not have a known length and are not accepted. Wrap them into a ``std::string_view``
or pass an iterator pair. The algorithms compare the elements the sequence exposes. They do not decode,
normalize, or segment Unicode text.

The sequence unit depends on the representation
-----------------------------------------------

* UTF-8 stored in a ``std::string`` is compared as ``char`` elements, so one Unicode code point can occupy
  multiple sequence positions.
* A ``std::u16string`` exposes UTF-16 code units. Code points outside of the basic multilingual plane are
  represented by surrogate pairs, which are two elements.
* A ``std::u32string`` exposes 32 bit code units. For valid UTF-32 this is one element per code point, but
  it still is no grapheme-cluster segmentation.

Applications that need a specific Unicode interpretation should decode, normalize, or segment their input
into the intended sequence units before calculating a metric.

Elements are compared by their value
------------------------------------

The two sequences can have different element types, e.g. a ``std::string`` and a ``std::u32string``.
Elements are equal when their values are equal, with the following rules:

* A plain ``char`` is always treated as a value between ``0`` and ``255``, independent of whether ``char``
  is signed on the platform. A Latin-1 ``"\xe9"`` stored in a ``std::string`` is equal to ``U"\u00e9"``
  stored in a ``std::u32string``.
* A negative signed value is never equal to an unsigned value. ``int32_t(-1)`` and ``uint32_t(0xFFFFFFFF)``
  are different.
* The exception is ``uint64_t``. A negative value ``x`` of any signed type (``int8_t`` to ``int64_t``) is
  equal to the ``uint64_t`` value ``2**64 + x``. So ``-1`` is equal to ``UINT64_MAX``, and all ``uint64_t``
  values from ``2**63`` to ``UINT64_MAX`` are equal to a negative signed value.
