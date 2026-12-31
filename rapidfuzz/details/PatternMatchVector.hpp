/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2022 Max Bachmann */

#pragma once
#include <array>
#include <stdint.h>
#include <stdio.h>
#include <type_traits>
#include <vector>

#include "rapidfuzz/details/GrowingHashmap.hpp"
#include "rapidfuzz/details/Matrix.hpp"
#include "rapidfuzz/details/Range.hpp"
#include "rapidfuzz/details/intrinsics.hpp"

namespace rapidfuzz {
namespace detail {

struct BitvectorHashmap {
    BitvectorHashmap() : m_map()
    {}

    template <typename CharT>
    uint64_t get(CharT key) const noexcept
    {
        return m_map[lookup(static_cast<uint64_t>(key))].value;
    }

    template <typename CharT>
    const uint64_t* get_ptr(CharT key) const noexcept
    {
        return &m_map[lookup(static_cast<uint64_t>(key))].value;
    }

    template <typename CharT>
    uint64_t& operator[](CharT key) noexcept
    {
        uint32_t i = lookup(static_cast<uint64_t>(key));
        m_map[i].key = static_cast<uint64_t>(key);
        return m_map[i].value;
    }

private:
    /**
     * lookup key inside the hashmap using a similar collision resolution
     * strategy to CPython and Ruby
     */
    uint32_t lookup(uint64_t key) const noexcept
    {
        uint32_t i = key % 128;

        if (!m_map[i].value || m_map[i].key == key) return i;

        uint64_t perturb = key;
        while (true) {
            i = (static_cast<uint64_t>(i) * 5 + perturb + 1) % 128;
            if (!m_map[i].value || m_map[i].key == key) return i;

            perturb >>= 5;
        }
    }

    struct MapElem {
        uint64_t key = 0;
        uint64_t value = 0;
    };
    std::array<MapElem, 128> m_map;
};

struct PatternMatchVector {
    PatternMatchVector() : m_extendedAscii()
    {}

    template <typename InputIt>
    PatternMatchVector(const Range<InputIt>& s) : m_extendedAscii()
    {
        insert(s);
    }

    size_t size() const noexcept
    {
        return 1;
    }

    template <typename InputIt>
    void insert(const Range<InputIt>& s) noexcept
    {
        uint64_t mask = 1;
        for (const auto& ch : s) {
            insert_mask(ch, mask);
            mask <<= 1;
        }
    }

    template <typename CharT>
    void insert(CharT key, int64_t pos) noexcept
    {
        insert_mask(key, UINT64_C(1) << pos);
    }

    uint64_t get(char key) const noexcept
    {
        /** treat char as value between 0 and 127 for performance reasons */
        return m_extendedAscii[static_cast<uint8_t>(key)];
    }

    template <typename CharT>
    uint64_t get(CharT key) const noexcept
    {
        if (key >= 0 && key <= 255)
            return m_extendedAscii[static_cast<uint8_t>(key)];
        else
            return m_map.get(key);
    }

    template <typename CharT>
    uint64_t get(size_t block, CharT key) const noexcept
    {
        assert(block == 0);
        (void)block;
        return get(key);
    }

    static constexpr size_t group_size = 1;

    /**
     * all values of 1 byte character types are stored in the extended ascii table. They never require a
     * hashmap lookup and a pointer returned by get_row is valid for all following blocks
     */
    template <typename CharT>
    static constexpr bool extended_ascii_only() noexcept
    {
        return std::is_same<CharT, char>::value || std::is_same<CharT, unsigned char>::value;
    }

    template <typename CharT>
    const uint64_t* get_row(size_t block, CharT key) const noexcept
    {
        assert(block == 0);
        (void)block;
        if (key >= 0 && key <= 255)
            return &m_extendedAscii[static_cast<uint8_t>(key)];
        else
            return m_map.get_ptr(key);
    }

    const uint64_t* get_row(size_t block, char key) const noexcept
    {
        return get_row(block, static_cast<uint8_t>(key));
    }

    void insert_mask(char key, uint64_t mask) noexcept
    {
        /** treat char as value between 0 and 127 for performance reasons */
        m_extendedAscii[static_cast<uint8_t>(key)] |= mask;
    }

    template <typename CharT>
    void insert_mask(CharT key, uint64_t mask) noexcept
    {
        if (key >= 0 && key <= 255)
            m_extendedAscii[static_cast<uint8_t>(key)] |= mask;
        else
            m_map[key] |= mask;
    }

private:
    BitvectorHashmap m_map;
    std::array<uint64_t, 256> m_extendedAscii;
};

struct BlockPatternMatchVector {
    /**
     * characters outside of 0-255 are stored per group of group_size consecutive blocks:
     * a hashmap maps the character to a row holding its bitvectors for all blocks of the group.
     * The simd kernels load a whole simd vector of blocks from a single row, so group_size has to be a
     * multiple of the number of 64 bit words in a simd vector (4 for AVX2).
     */
    static constexpr size_t group_size = 4;

    /**
     * all values of 1 byte character types are stored in the extended ascii table. They never require a
     * hashmap lookup and a pointer returned by get_row is valid for all following blocks
     */
    template <typename CharT>
    static constexpr bool extended_ascii_only() noexcept
    {
        return std::is_same<CharT, char>::value || std::is_same<CharT, unsigned char>::value;
    }

    BlockPatternMatchVector() = delete;

    BlockPatternMatchVector(size_t str_len)
        : m_block_count(ceil_div(str_len, 64)), m_extendedAscii(256, m_block_count, 0)
    {}

    template <typename InputIt>
    BlockPatternMatchVector(const Range<InputIt>& s) : BlockPatternMatchVector(s.size())
    {
        insert(s);
    }

    size_t size() const noexcept
    {
        return m_block_count;
    }

    void grow(size_t block_count)
    {
        if (block_count <= m_block_count) return;

        BitMatrix<uint64_t> extended(256, block_count, 0);
        for (size_t ch = 0; ch < 256 && m_block_count; ++ch)
            std::copy_n(&m_extendedAscii[ch][0], m_block_count, &extended[ch][0]);
        m_extendedAscii.swap(extended);
        if (!m_groups.empty()) m_groups.resize(ceil_div(block_count, group_size));
        m_block_count = block_count;
    }

    template <typename CharT>
    void insert(size_t block, CharT ch, int pos) noexcept
    {
        uint64_t mask = UINT64_C(1) << pos;
        insert_mask(block, ch, mask);
    }

    /**
     * @warning undefined behavior if iterator \p first is greater than \p last
     * @tparam InputIt
     * @param first
     * @param last
     */
    template <typename InputIt>
    void insert(const Range<InputIt>& s) noexcept
    {
        uint64_t mask = 1;
        size_t i = 0;
        for (auto iter = s.begin(); iter != s.end(); ++iter, ++i) {
            size_t block = i / 64;
            insert_mask(block, *iter, mask);
            mask = rotl(mask, 1);
        }
    }

    template <typename CharT>
    void insert_mask(size_t block, CharT key, uint64_t mask) noexcept
    {
        assert(block < size());
        if (key >= 0 && key <= 255)
            m_extendedAscii[static_cast<uint8_t>(key)][block] |= mask;
        else {
            if (m_groups.empty()) m_groups.resize(ceil_div(m_block_count, group_size));
            m_groups[block / group_size].insert_mask(static_cast<uint64_t>(key), block % group_size, mask);
        }
    }

    void insert_mask(size_t block, char key, uint64_t mask) noexcept
    {
        insert_mask(block, static_cast<uint8_t>(key), mask);
    }

    template <typename CharT>
    uint64_t get(size_t block, CharT key) const noexcept
    {
        if (key >= 0 && key <= 255)
            return m_extendedAscii[static_cast<uint8_t>(key)][block];
        else
            return group_row(block, key)[block % group_size];
    }

    uint64_t get(size_t block, char key) const noexcept
    {
        return get(block, static_cast<uint8_t>(key));
    }

    /**
     * returns a pointer p with p[i] == get(block + i, key) for all blocks block + i in the group of block
     */
    template <typename CharT>
    const uint64_t* get_row(size_t block, CharT key) const noexcept
    {
        if (key >= 0 && key <= 255)
            return &m_extendedAscii[static_cast<uint8_t>(key)][block];
        else
            return group_row(block, key) + block % group_size;
    }

    const uint64_t* get_row(size_t block, char key) const noexcept
    {
        return get_row(block, static_cast<uint8_t>(key));
    }

private:
    static const uint64_t* zero_row() noexcept
    {
        static const uint64_t zeros[group_size] = {};
        return zeros;
    }

    struct Group {
        static constexpr size_t slot_count = 128 * group_size;

        struct Slot {
            uint64_t key;
            size_t row; /* index of the row + 1, 0 marks an empty slot */
        };

        Group() : m_slots()
        {}

        size_t lookup(uint64_t key) const noexcept
        {
            size_t i = key % slot_count;
            uint64_t perturb = key;
            while (m_slots[i].row && m_slots[i].key != key) {
                i = (i * 5 + perturb + 1) % slot_count;
                perturb >>= 5;
            }
            return i;
        }

        const uint64_t* row(uint64_t key) const noexcept
        {
            const Slot& slot = m_slots[lookup(key)];
            return slot.row ? &m_rows[(slot.row - 1) * group_size] : zero_row();
        }

        void insert_mask(uint64_t key, size_t pos, uint64_t mask)
        {
            Slot& slot = m_slots[lookup(key)];
            if (!slot.row) {
                slot.key = key;
                m_rows.resize(m_rows.size() + group_size, 0);
                slot.row = m_rows.size() / group_size;
            }
            m_rows[(slot.row - 1) * group_size + pos] |= mask;
        }

        std::array<Slot, slot_count> m_slots;
        std::vector<uint64_t> m_rows;
    };

    template <typename CharT>
    const uint64_t* group_row(size_t block, CharT key) const noexcept
    {
        if (m_groups.empty()) return zero_row();
        return m_groups[block / group_size].row(static_cast<uint64_t>(key));
    }

    size_t m_block_count;
    std::vector<Group> m_groups;
    BitMatrix<uint64_t> m_extendedAscii;
};

} // namespace detail
} // namespace rapidfuzz
