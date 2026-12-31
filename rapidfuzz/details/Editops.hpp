/* SPDX-License-Identifier: MIT */
/* Copyright © 2020 Max Bachmann */

#pragma once

#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/config.hpp"
#include <algorithm>
#include <stddef.h>
#include <stdexcept>
#include <stdint.h>
#include <vector>

namespace rapidfuzz {

/** @defgroup EditOperations Edit operations */

/**
 * @brief Edit operation types used by the Levenshtein distance
 * @ingroup EditOperations
 */
enum class EditType {
    None = 0,     /**< No Operation required */
    Replace = 1,  /**< Replace a character if a string by another character */
    Insert = 2,   /**< Insert a character into a string */
    Delete = 3,   /**< Delete a character from a string */
    Transpose = 4 /**< Exchange two characters of a string */
};

/**
 * @brief A single edit operation of type `type`, which is applied to the source string
 * @ingroup EditOperations
 *
 * - `Replace`: replace the character at `src_pos` with the character at `dest_pos`
 * - `Insert`: insert the character from `dest_pos` at `src_pos`
 * - `Delete`: delete the character at `src_pos`
 * - `Transpose`: exchange the characters at `src_pos` and `src_pos2`, which end up at `dest_pos2` and
 *   `dest_pos`. Characters between them are handled by their own operations
 */
struct EditOp {
    EditType type;    /**< type of the edit operation */
    size_t src_pos;   /**< index into the source string */
    size_t dest_pos;  /**< index into the destination string */
    size_t src_pos2;  /**< second index into the source string (only Transpose) */
    size_t dest_pos2; /**< second index into the destination string (only Transpose) */

    EditOp() : type(EditType::None), src_pos(0), dest_pos(0), src_pos2(0), dest_pos2(0)
    {}

    EditOp(EditType type_, size_t src_pos_, size_t dest_pos_)
        : type(type_), src_pos(src_pos_), dest_pos(dest_pos_), src_pos2(0), dest_pos2(0)
    {}

    EditOp(EditType type_, size_t src_pos_, size_t dest_pos_, size_t src_pos2_, size_t dest_pos2_)
        : type(type_), src_pos(src_pos_), dest_pos(dest_pos_), src_pos2(src_pos2_), dest_pos2(dest_pos2_)
    {}
};

inline bool operator==(EditOp a, EditOp b)
{
    if (a.type != b.type || a.src_pos != b.src_pos || a.dest_pos != b.dest_pos) return false;

    return a.type != EditType::Transpose || (a.src_pos2 == b.src_pos2 && a.dest_pos2 == b.dest_pos2);
}

inline bool operator!=(EditOp a, EditOp b)
{
    return !(a == b);
}

/**
 * @brief A single edit operation of type `type`, which is applied to ranges of the source string
 * @ingroup EditOperations
 *
 * - `None`: `s1[src_begin:src_end] == s2[dest_begin:dest_end]`
 * - `Replace`: `s1[src_begin:src_end]` should be replaced by `s2[dest_begin:dest_end]`
 * - `Insert`: `s2[dest_begin:dest_end]` should be inserted at `s1[src_begin:src_begin]`. Note that
 *   `src_begin == src_end` in this case.
 * - `Delete`: `s1[src_begin:src_end]` should be deleted. Note that `dest_begin == dest_end` in this case.
 * - `Transpose`: the first and last character of `s1[src_begin:src_end]` exchange their places, so it
 *   becomes `s2[dest_begin:dest_end]`. Characters in between are deleted (`"axb" -> "ba"`) or inserted
 *   (`"ab" -> "bxa"`), so at most one of the two ranges is longer than 2.
 */
struct Opcode {
    EditType type;     /**< type of the edit operation */
    size_t src_begin;  /**< index into the source string */
    size_t src_end;    /**< index into the source string */
    size_t dest_begin; /**< index into the destination string */
    size_t dest_end;   /**< index into the destination string */

    Opcode() : type(EditType::None), src_begin(0), src_end(0), dest_begin(0), dest_end(0)
    {}

    Opcode(EditType type_, size_t src_begin_, size_t src_end_, size_t dest_begin_, size_t dest_end_)
        : type(type_), src_begin(src_begin_), src_end(src_end_), dest_begin(dest_begin_), dest_end(dest_end_)
    {}
};

inline bool operator==(Opcode a, Opcode b)
{
    return (a.type == b.type) && (a.src_begin == b.src_begin) && (a.src_end == b.src_end) &&
           (a.dest_begin == b.dest_begin) && (a.dest_end == b.dest_end);
}

inline bool operator!=(Opcode a, Opcode b)
{
    return !(a == b);
}

namespace detail {
template <typename Vec>
auto vector_slice(const Vec& vec, int start, int stop, int step) -> Vec
{
    Vec new_vec;

    if (step == 0) throw std::invalid_argument("slice step cannot be zero");
    if (step < 0) throw std::invalid_argument("step sizes below 0 lead to an invalid order of editops");

    if (start < 0)
        start = std::max<int>(start + static_cast<int>(vec.size()), 0);
    else if (start > static_cast<int>(vec.size()))
        start = static_cast<int>(vec.size());

    if (stop < 0)
        stop = std::max<int>(stop + static_cast<int>(vec.size()), 0);
    else if (stop > static_cast<int>(vec.size()))
        stop = static_cast<int>(vec.size());

    if (start >= stop) return new_vec;

    int count = (stop - 1 - start) / step + 1;
    new_vec.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i)
        new_vec.push_back(vec[static_cast<size_t>(start + i * step)]);

    return new_vec;
}

template <typename Vec>
void vector_remove_slice(Vec& vec, int start, int stop, int step)
{
    if (step == 0) throw std::invalid_argument("slice step cannot be zero");
    if (step < 0) throw std::invalid_argument("step sizes below 0 lead to an invalid order of editops");

    if (start < 0)
        start = std::max<int>(start + static_cast<int>(vec.size()), 0);
    else if (start > static_cast<int>(vec.size()))
        start = static_cast<int>(vec.size());

    if (stop < 0)
        stop = std::max<int>(stop + static_cast<int>(vec.size()), 0);
    else if (stop > static_cast<int>(vec.size()))
        stop = static_cast<int>(vec.size());

    if (start >= stop) return;

    auto iter = vec.begin() + start;
    for (int i = start; i < static_cast<int>(vec.size()); i++)
        if (i >= stop || ((i - start) % step != 0)) *(iter++) = vec[static_cast<size_t>(i)];

    vec.resize(static_cast<size_t>(std::distance(vec.begin(), iter)));
    vec.shrink_to_fit();
}

} // namespace detail

class Opcodes;

/**
 * @brief List of EditOp that describes how to turn a source string into a destination string
 * @ingroup EditOperations
 *
 * It behaves like a `std::vector<EditOp>` (element access, iterators, capacity and modifiers) and
 * additionally stores the lengths of the source and destination string.
 */
class Editops : private std::vector<EditOp> {
public:
    using std::vector<EditOp>::size_type;

    Editops() noexcept : src_len(0), dest_len(0)
    {}

    Editops(size_type count, const EditOp& value) : std::vector<EditOp>(count, value), src_len(0), dest_len(0)
    {}

    explicit Editops(size_type count) : std::vector<EditOp>(count), src_len(0), dest_len(0)
    {}

    Editops(const Editops& other)
        : std::vector<EditOp>(other), src_len(other.src_len), dest_len(other.dest_len)
    {}

    /** @brief Converts Opcodes into the corresponding edit operations */
    Editops(const Opcodes& other);

    Editops(Editops&& other) noexcept : src_len(0), dest_len(0)
    {
        swap(other);
    }

    Editops& operator=(Editops other) noexcept
    {
        swap(other);
        return *this;
    }

    /* Element access */
    using std::vector<EditOp>::at;
    using std::vector<EditOp>::operator[];
    using std::vector<EditOp>::front;
    using std::vector<EditOp>::back;
    using std::vector<EditOp>::data;

    /* Iterators */
    using std::vector<EditOp>::begin;
    using std::vector<EditOp>::cbegin;
    using std::vector<EditOp>::end;
    using std::vector<EditOp>::cend;
    using std::vector<EditOp>::rbegin;
    using std::vector<EditOp>::crbegin;
    using std::vector<EditOp>::rend;
    using std::vector<EditOp>::crend;

    /* Capacity */
    using std::vector<EditOp>::empty;
    using std::vector<EditOp>::size;
    using std::vector<EditOp>::max_size;
    using std::vector<EditOp>::reserve;
    using std::vector<EditOp>::capacity;
    using std::vector<EditOp>::shrink_to_fit;

    /* Modifiers */
    using std::vector<EditOp>::clear;
    using std::vector<EditOp>::insert;
    using std::vector<EditOp>::emplace;
    using std::vector<EditOp>::erase;
    using std::vector<EditOp>::push_back;
    using std::vector<EditOp>::emplace_back;
    using std::vector<EditOp>::pop_back;
    using std::vector<EditOp>::resize;

    void swap(Editops& rhs) noexcept
    {
        std::swap(src_len, rhs.src_len);
        std::swap(dest_len, rhs.dest_len);
        std::vector<EditOp>::swap(rhs);
    }

    /** @brief Returns the edit operations selected by the slice `[start:stop:step]` (same semantics as in
     * Python) */
    Editops slice(int start, int stop, int step = 1) const
    {
        Editops ed_slice = detail::vector_slice(*this, start, stop, step);
        ed_slice.src_len = src_len;
        ed_slice.dest_len = dest_len;
        return ed_slice;
    }

    /** @brief Removes the edit operations selected by the slice `[start:stop:step]` */
    void remove_slice(int start, int stop, int step = 1)
    {
        detail::vector_remove_slice(*this, start, stop, step);
    }

    /** @brief Returns the edit operations in reversed order */
    Editops reverse() const
    {
        Editops reversed = *this;
        std::reverse(reversed.begin(), reversed.end());
        return reversed;
    }

    /** @brief Returns the length of the source string */
    size_t get_src_len() const noexcept
    {
        return src_len;
    }
    /** @brief Sets the length of the source string */
    void set_src_len(size_t len) noexcept
    {
        src_len = len;
    }
    /** @brief Returns the length of the destination string */
    size_t get_dest_len() const noexcept
    {
        return dest_len;
    }
    /** @brief Sets the length of the destination string */
    void set_dest_len(size_t len) noexcept
    {
        dest_len = len;
    }

    /**
     * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
     */
    template <typename ReturnType, typename InputIt1, typename InputIt2>
    ReturnType apply(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2) const;

    /**
     * @brief Applies the edit operations to `s1` and returns the result.
     *
     * Characters that are inserted or replaced are taken from `s2`.
     *
     * @tparam ReturnType container type of the result, e.g. `std::string` or `std::vector<uint8_t>`
     * @param s1 source sequence the edit operations were calculated for
     * @param s2 destination sequence the edit operations were calculated for
     * @return the result of applying the edit operations to `s1`
     */
    template <typename ReturnType, typename Sentence1, typename Sentence2>
    ReturnType apply(const Sentence1& s1, const Sentence2& s2) const;

    /** @brief Returns the edit operations that turn the destination string back into the source string */
    Editops inverse() const
    {
        Editops inv_ops = *this;
        std::swap(inv_ops.src_len, inv_ops.dest_len);
        for (auto& op : inv_ops) {
            std::swap(op.src_pos, op.dest_pos);
            if (op.type == EditType::Transpose)
                std::swap(op.src_pos2, op.dest_pos2);
            else if (op.type == EditType::Delete)
                op.type = EditType::Insert;
            else if (op.type == EditType::Insert)
                op.type = EditType::Delete;
        }
        return inv_ops;
    }

    /**
     * @brief Returns the edit operations that remain after removing `subsequence`
     * @throws std::invalid_argument if `subsequence` is not a subsequence of the edit operations, or if the
     * operations that are left do not fit into the source string once `subsequence` was applied
     */
    Editops remove_subsequence(const Editops& subsequence) const
    {
        Editops result;
        result.set_dest_len(dest_len);

        if (subsequence.size() > size()) throw std::invalid_argument("subsequence is not a subsequence");

        result.resize(size() - subsequence.size());

        /* offset to correct removed edit operations */
        ptrdiff_t offset = 0;
        auto op_iter = begin();
        auto op_end = end();
        size_t result_pos = 0;

        /* a hand-built list can delete one character several times, so a corrected position can wrap */
        auto shift = [](size_t pos, ptrdiff_t by) -> size_t {
            size_t shifted = pos + static_cast<size_t>(by);
            if ((by < 0) != (shifted < pos)) throw std::invalid_argument("List of edit operations invalid");
            return shifted;
        };

        /* A Transpose that is kept has to be corrected for the removed operations up to its second
         * position. The ones before it are part of offset, but the Delete / Insert operations between the
         * transposed characters follow it in the sequence, so they have to be looked up. sub_index is the
         * first operation of the subsequence, which was not removed yet. */
        auto add_kept = [&](const EditOp& op, size_t sub_index) {
            result[result_pos] = op;
            result[result_pos].src_pos = shift(op.src_pos, offset);

            if (op.type == EditType::Transpose) {
                ptrdiff_t offset2 = offset;
                for (size_t k = sub_index; k < subsequence.size() && subsequence[k].src_pos <= op.src_pos2;
                     ++k)
                {
                    if (subsequence[k].type == EditType::Insert)
                        offset2++;
                    else if (subsequence[k].type == EditType::Delete && subsequence[k].src_pos < op.src_pos2)
                        offset2--;
                }
                result[result_pos].src_pos2 = shift(op.src_pos2, offset2);
            }
            result_pos++;
        };

        size_t sub_index = 0;
        for (const auto& sop : subsequence) {
            for (; op_iter != op_end && sop != *op_iter; op_iter++) {
                if (result_pos >= result.size())
                    throw std::invalid_argument("subsequence is not a subsequence");

                add_kept(*op_iter, sub_index);
            }
            /* element of subsequence not part of the sequence */
            if (op_iter == op_end) throw std::invalid_argument("subsequence is not a subsequence");

            if (sop.type == EditType::Insert)
                offset++;
            else if (sop.type == EditType::Delete)
                offset--;
            op_iter++;
            sub_index++;
        }

        /* add remaining elements */
        for (; op_iter != op_end; op_iter++)
            add_kept(*op_iter, sub_index);

        /* The remaining operations start from the string after applying the subsequence. */
        result.set_src_len(shift(src_len, offset));

        for (const auto& op : result) {
            size_t pos = (op.type == EditType::Transpose) ? std::max(op.src_pos, op.src_pos2) : op.src_pos;
            if (pos > result.src_len || (pos == result.src_len && op.type != EditType::Insert))
                throw std::invalid_argument("List of edit operations invalid");
        }

        return result;
    }

private:
    size_t src_len;
    size_t dest_len;
};

inline bool operator==(const Editops& lhs, const Editops& rhs)
{
    if (lhs.get_src_len() != rhs.get_src_len() || lhs.get_dest_len() != rhs.get_dest_len()) return false;

    if (lhs.size() != rhs.size()) return false;

    return std::equal(lhs.begin(), lhs.end(), rhs.begin());
}

inline bool operator!=(const Editops& lhs, const Editops& rhs)
{
    return !(lhs == rhs);
}

inline void swap(Editops& lhs, Editops& rhs) noexcept(noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}

/**
 * @brief List of Opcode that describes how to turn a source string into a destination string
 * @ingroup EditOperations
 *
 * It behaves like a `std::vector<Opcode>`, offers the same `slice`, `reverse` and `inverse` as Editops and
 * stores the lengths of the source and destination string. It can be converted to and from Editops.
 */
class Opcodes : private std::vector<Opcode> {
public:
    using std::vector<Opcode>::size_type;

    Opcodes() noexcept : src_len(0), dest_len(0)
    {}

    Opcodes(size_type count, const Opcode& value) : std::vector<Opcode>(count, value), src_len(0), dest_len(0)
    {}

    explicit Opcodes(size_type count) : std::vector<Opcode>(count), src_len(0), dest_len(0)
    {}

    Opcodes(const Opcodes& other)
        : std::vector<Opcode>(other), src_len(other.src_len), dest_len(other.dest_len)
    {}

    Opcodes(const Editops& other);

    Opcodes(Opcodes&& other) noexcept : src_len(0), dest_len(0)
    {
        swap(other);
    }

    Opcodes& operator=(Opcodes other) noexcept
    {
        swap(other);
        return *this;
    }

    /* Element access */
    using std::vector<Opcode>::at;
    using std::vector<Opcode>::operator[];
    using std::vector<Opcode>::front;
    using std::vector<Opcode>::back;
    using std::vector<Opcode>::data;

    /* Iterators */
    using std::vector<Opcode>::begin;
    using std::vector<Opcode>::cbegin;
    using std::vector<Opcode>::end;
    using std::vector<Opcode>::cend;
    using std::vector<Opcode>::rbegin;
    using std::vector<Opcode>::crbegin;
    using std::vector<Opcode>::rend;
    using std::vector<Opcode>::crend;

    /* Capacity */
    using std::vector<Opcode>::empty;
    using std::vector<Opcode>::size;
    using std::vector<Opcode>::max_size;
    using std::vector<Opcode>::reserve;
    using std::vector<Opcode>::capacity;
    using std::vector<Opcode>::shrink_to_fit;

    /* Modifiers */
    using std::vector<Opcode>::clear;
    using std::vector<Opcode>::insert;
    using std::vector<Opcode>::emplace;
    using std::vector<Opcode>::erase;
    using std::vector<Opcode>::push_back;
    using std::vector<Opcode>::emplace_back;
    using std::vector<Opcode>::pop_back;
    using std::vector<Opcode>::resize;

    void swap(Opcodes& rhs) noexcept
    {
        std::swap(src_len, rhs.src_len);
        std::swap(dest_len, rhs.dest_len);
        std::vector<Opcode>::swap(rhs);
    }

    /** @brief Returns the opcodes selected by the slice `[start:stop:step]` (same semantics as in Python) */
    Opcodes slice(int start, int stop, int step = 1) const
    {
        Opcodes ed_slice = detail::vector_slice(*this, start, stop, step);
        ed_slice.src_len = src_len;
        ed_slice.dest_len = dest_len;
        return ed_slice;
    }

    /** @brief Returns the opcodes in reversed order */
    Opcodes reverse() const
    {
        Opcodes reversed = *this;
        std::reverse(reversed.begin(), reversed.end());
        return reversed;
    }

    /** @brief Returns the length of the source string */
    size_t get_src_len() const noexcept
    {
        return src_len;
    }
    /** @brief Sets the length of the source string */
    void set_src_len(size_t len) noexcept
    {
        src_len = len;
    }
    /** @brief Returns the length of the destination string */
    size_t get_dest_len() const noexcept
    {
        return dest_len;
    }
    /** @brief Sets the length of the destination string */
    void set_dest_len(size_t len) noexcept
    {
        dest_len = len;
    }

    /**
     * @brief Overload taking the sequences as iterator ranges `[first1, last1)` and `[first2, last2)`.
     */
    template <typename ReturnType, typename InputIt1, typename InputIt2>
    ReturnType apply(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2) const;

    /**
     * @brief Applies the opcodes to `s1` and returns the result.
     *
     * Characters that are inserted or replaced are taken from `s2`.
     *
     * @tparam ReturnType container type of the result, e.g. `std::string` or `std::vector<uint8_t>`
     * @param s1 source sequence the opcodes were calculated for
     * @param s2 destination sequence the opcodes were calculated for
     * @return the result of applying the opcodes to `s1`
     */
    template <typename ReturnType, typename Sentence1, typename Sentence2>
    ReturnType apply(const Sentence1& s1, const Sentence2& s2) const;

    /** @brief Returns the opcodes that turn the destination string back into the source string */
    Opcodes inverse() const
    {
        Opcodes inv_ops = *this;
        std::swap(inv_ops.src_len, inv_ops.dest_len);
        for (auto& op : inv_ops) {
            std::swap(op.src_begin, op.dest_begin);
            std::swap(op.src_end, op.dest_end);
            if (op.type == EditType::Delete)
                op.type = EditType::Insert;
            else if (op.type == EditType::Insert)
                op.type = EditType::Delete;
        }
        return inv_ops;
    }

private:
    size_t src_len;
    size_t dest_len;
};

inline bool operator==(const Opcodes& lhs, const Opcodes& rhs)
{
    if (lhs.get_src_len() != rhs.get_src_len() || lhs.get_dest_len() != rhs.get_dest_len()) return false;

    if (lhs.size() != rhs.size()) return false;

    return std::equal(lhs.begin(), lhs.end(), rhs.begin());
}

inline bool operator!=(const Opcodes& lhs, const Opcodes& rhs)
{
    return !(lhs == rhs);
}

inline void swap(Opcodes& lhs, Opcodes& rhs) noexcept(noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}

inline Editops::Editops(const Opcodes& other)
{
    src_len = other.get_src_len();
    dest_len = other.get_dest_len();
    for (const auto& op : other) {
        if (op.type != EditType::None && (op.src_begin > op.src_end || op.dest_begin > op.dest_end))
            throw std::invalid_argument("invalid opcode range");

        switch (op.type) {
        case EditType::None: break;

        case EditType::Replace:
        {
            size_t src_count = op.src_end - op.src_begin;
            size_t dest_count = op.dest_end - op.dest_begin;
            size_t common = std::min(src_count, dest_count);
            for (size_t j = 0; j < common; j++)
                push_back({EditType::Replace, op.src_begin + j, op.dest_begin + j});
            /* whatever the longer range has beyond the shared length is deleted / inserted */
            for (size_t j = common; j < src_count; j++)
                push_back({EditType::Delete, op.src_begin + j, op.dest_end});
            for (size_t j = common; j < dest_count; j++)
                push_back({EditType::Insert, op.src_end, op.dest_begin + j});
            break;
        }

        case EditType::Insert:
            if (op.src_begin != op.src_end) throw std::invalid_argument("invalid insert opcode");

            for (size_t j = 0; j < op.dest_end - op.dest_begin; j++)
                push_back({EditType::Insert, op.src_begin, op.dest_begin + j});
            break;

        case EditType::Delete:
            if (op.dest_begin != op.dest_end) throw std::invalid_argument("invalid delete opcode");

            for (size_t j = 0; j < op.src_end - op.src_begin; j++)
                push_back({EditType::Delete, op.src_begin + j, op.dest_begin});
            break;

        case EditType::Transpose:
        {
            size_t src_count = op.src_end - op.src_begin;
            size_t dest_count = op.dest_end - op.dest_begin;
            if (src_count < 2 || dest_count < 2 || (src_count > 2 && dest_count > 2))
                throw std::invalid_argument("invalid transpose opcode");

            push_back({EditType::Transpose, op.src_begin, op.dest_begin, op.src_end - 1, op.dest_end - 1});
            /* characters between the transposed ones are deleted / inserted */
            for (size_t j = 1; j + 1 < src_count; j++)
                push_back({EditType::Delete, op.src_begin + j, op.dest_begin + 1});
            for (size_t j = 1; j + 1 < dest_count; j++)
                push_back({EditType::Insert, op.src_end - 1, op.dest_begin + j});
            break;
        }
        }
    }
}

inline Opcodes::Opcodes(const Editops& other)
{
    src_len = other.get_src_len();
    dest_len = other.get_dest_len();
    size_t src_pos = 0;
    size_t dest_pos = 0;

    /* opcodes are contiguous and editops only move forward, so no opcode may end before it begins */
    auto add_opcode = [&](const Opcode& op) {
        if (op.src_begin > op.src_end || op.dest_begin > op.dest_end)
            throw std::invalid_argument("List of edit operations invalid");
        push_back(op);
    };

    for (size_t i = 0; i < other.size();) {
        if (src_pos != other[i].src_pos || dest_pos != other[i].dest_pos) {
            add_opcode({EditType::None, src_pos, other[i].src_pos, dest_pos, other[i].dest_pos});
            src_pos = other[i].src_pos;
            dest_pos = other[i].dest_pos;
        }

        if (other[i].type == EditType::Transpose) {
            const EditOp& op = other[i];
            if (op.src_pos2 <= op.src_pos || op.dest_pos2 <= op.dest_pos)
                throw std::invalid_argument("invalid transpose operation");

            size_t deletes = op.src_pos2 - op.src_pos - 1;
            size_t inserts = op.dest_pos2 - op.dest_pos - 1;
            if (deletes != 0 && inserts != 0) throw std::invalid_argument("invalid transpose operation");

            /* opcodes describe the transposed range as one block, so all characters between the
             * transposed ones have to be deleted / inserted by the following operations */
            if (deletes + inserts >= other.size() - i)
                throw std::invalid_argument("transpose operation without its deletes / inserts");

            for (size_t j = 1; j <= deletes; ++j) {
                const EditOp& del = other[i + j];
                if (del.type != EditType::Delete || del.src_pos != op.src_pos + j ||
                    del.dest_pos != op.dest_pos + 1)
                    throw std::invalid_argument("transpose operation without its deletes");
            }
            for (size_t j = 1; j <= inserts; ++j) {
                const EditOp& ins = other[i + j];
                if (ins.type != EditType::Insert || ins.src_pos != op.src_pos2 ||
                    ins.dest_pos != op.dest_pos + j)
                    throw std::invalid_argument("transpose operation without its inserts");
            }

            add_opcode({EditType::Transpose, op.src_pos, op.src_pos2 + 1, op.dest_pos, op.dest_pos2 + 1});
            src_pos = op.src_pos2 + 1;
            dest_pos = op.dest_pos2 + 1;
            i += 1 + deletes + inserts;
            continue;
        }

        size_t src_begin = src_pos;
        size_t dest_begin = dest_pos;
        EditType type = other[i].type;
        do {
            switch (type) {
            case EditType::None: break;

            case EditType::Replace:
                src_pos++;
                dest_pos++;
                break;

            case EditType::Insert: dest_pos++; break;

            case EditType::Delete: src_pos++; break;

            case EditType::Transpose: break; /* handled above */
            }
            i++;
        } while (i < other.size() && other[i].type == type && src_pos == other[i].src_pos &&
                 dest_pos == other[i].dest_pos);

        add_opcode({type, src_begin, src_pos, dest_begin, dest_pos});
    }

    if (src_pos < other.get_src_len() || dest_pos < other.get_dest_len()) {
        add_opcode({EditType::None, src_pos, other.get_src_len(), dest_pos, other.get_dest_len()});
    }
}

namespace detail {
template <typename ReturnType, typename InputIt1, typename InputIt2>
ReturnType editops_apply_impl(const Editops& ops, InputIt1 first1, InputIt1 last1, InputIt2 first2,
                              InputIt2 last2)
{
    auto len1 = static_cast<size_t>(std::distance(first1, last1));
    auto len2 = static_cast<size_t>(std::distance(first2, last2));

    /* result is at most len1 + ops.size(): every source character is copied at most once and every
     * Insert adds one character from the destination string */
    ReturnType res_str;
    res_str.resize(len1 + ops.size());
    size_t src_pos = 0;
    size_t dest_pos = 0;

    /* A Transpose exchanges the characters at pending_src1 and pending_src2 of the source string. The
     * character from pending_src2 is written when the Transpose is reached. The one from pending_src1 is
     * written once the source position pending_src2 is reached, so the characters between them are
     * handled by their own operations (or are just copied if they were removed from the editops). */
    bool pending = false;
    size_t pending_src1 = 0;
    size_t pending_src2 = 0;

    auto skip_source = [&]() {
        if (src_pos >= len1) throw std::out_of_range("editops do not fit the source string");
        if (pending && src_pos == pending_src2) pending = false;
        src_pos++;
    };
    auto copy_source = [&]() {
        size_t pos = (pending && src_pos == pending_src2) ? pending_src1 : src_pos;
        res_str[dest_pos++] =
            static_cast<typename ReturnType::value_type>(first1[static_cast<ptrdiff_t>(pos)]);
        skip_source();
    };

    for (const auto& op : ops) {
        /* matches between last and current editop */
        if (src_pos < op.src_pos) {
            if (op.src_pos > len1) throw std::out_of_range("editops do not fit the source string");
            while (src_pos < op.src_pos)
                copy_source();
        }

        switch (op.type) {
        case EditType::None:
        case EditType::Replace:
            if (op.dest_pos >= len2) throw std::out_of_range("editops do not fit the destination string");
            res_str[dest_pos] =
                static_cast<typename ReturnType::value_type>(first2[static_cast<ptrdiff_t>(op.dest_pos)]);
            skip_source();
            dest_pos++;
            break;
        case EditType::Insert:
            if (op.dest_pos >= len2) throw std::out_of_range("editops do not fit the destination string");
            res_str[dest_pos] =
                static_cast<typename ReturnType::value_type>(first2[static_cast<ptrdiff_t>(op.dest_pos)]);
            dest_pos++;
            break;
        case EditType::Delete: skip_source(); break;
        case EditType::Transpose:
            if (op.src_pos2 <= op.src_pos || op.src_pos2 >= len1)
                throw std::out_of_range("editops do not fit the source string");
            if (pending || src_pos != op.src_pos)
                throw std::invalid_argument("editops are not sorted or transpositions overlap");

            res_str[dest_pos++] =
                static_cast<typename ReturnType::value_type>(first1[static_cast<ptrdiff_t>(op.src_pos2)]);
            pending = true;
            pending_src1 = op.src_pos;
            pending_src2 = op.src_pos2;
            src_pos++;
            break;
        }
    }

    /* matches after the last editop */
    while (src_pos < len1)
        copy_source();

    res_str.resize(dest_pos);
    return res_str;
}

template <typename ReturnType, typename InputIt1, typename InputIt2>
ReturnType opcodes_apply_impl(const Opcodes& ops, InputIt1 first1, InputIt1 last1, InputIt2 first2,
                              InputIt2 last2)
{
    auto len1 = static_cast<size_t>(std::distance(first1, last1));
    auto len2 = static_cast<size_t>(std::distance(first2, last2));

    ReturnType res_str;
    res_str.resize(len1 + len2);
    size_t dest_pos = 0;

    /* opcodes generated by the library never overlap, so len1 + len2 is sufficient for them. User
     * constructed opcodes might overlap, so the buffer grows when required. */
    auto ensure_space = [&](size_t count) {
        if (count > res_str.size() - dest_pos) res_str.resize(std::max(res_str.size() * 2, dest_pos + count));
    };

    for (const auto& op : ops) {
        if (op.src_end > len1) throw std::out_of_range("opcodes do not fit the source string");

        switch (op.type) {
        case EditType::None:
            if (op.src_begin < op.src_end) {
                ensure_space(op.src_end - op.src_begin);
                for (auto i = op.src_begin; i < op.src_end; ++i) {
                    res_str[dest_pos++] =
                        static_cast<typename ReturnType::value_type>(first1[static_cast<ptrdiff_t>(i)]);
                }
            }
            break;
        case EditType::Replace:
        case EditType::Insert:
        case EditType::Transpose:
            if (op.dest_end > len2) throw std::out_of_range("opcodes do not fit the destination string");
            if (op.dest_begin < op.dest_end) {
                ensure_space(op.dest_end - op.dest_begin);
                for (auto i = op.dest_begin; i < op.dest_end; ++i) {
                    res_str[dest_pos++] =
                        static_cast<typename ReturnType::value_type>(first2[static_cast<ptrdiff_t>(i)]);
                }
            }
            break;
        case EditType::Delete: break;
        }
    }

    res_str.resize(dest_pos);
    return res_str;
}

} // namespace detail

template <typename ReturnType, typename InputIt1, typename InputIt2>
ReturnType Editops::apply(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2) const
{
    return detail::editops_apply_impl<ReturnType>(*this, first1, last1, first2, last2);
}

template <typename ReturnType, typename Sentence1, typename Sentence2>
ReturnType Editops::apply(const Sentence1& s1, const Sentence2& s2) const
{
    return detail::editops_apply_impl<ReturnType>(*this, detail::to_begin(s1), detail::to_end(s1),
                                                  detail::to_begin(s2), detail::to_end(s2));
}

template <typename ReturnType, typename InputIt1, typename InputIt2>
ReturnType Opcodes::apply(InputIt1 first1, InputIt1 last1, InputIt2 first2, InputIt2 last2) const
{
    return detail::opcodes_apply_impl<ReturnType>(*this, first1, last1, first2, last2);
}

template <typename ReturnType, typename Sentence1, typename Sentence2>
ReturnType Opcodes::apply(const Sentence1& s1, const Sentence2& s2) const
{
    return detail::opcodes_apply_impl<ReturnType>(*this, detail::to_begin(s1), detail::to_end(s1),
                                                  detail::to_begin(s2), detail::to_end(s2));
}

} // namespace rapidfuzz
