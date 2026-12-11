#pragma once
#include <algorithm>
#include <deque>
#include <iostream>
#include <limits>
#include <rapidfuzz/distance/Levenshtein.hpp>
#include <utility>
#include <vector>

static inline bool extract_strings(const uint8_t* data, size_t size, std::vector<uint8_t>& s1,
                                   std::vector<uint8_t>& s2)
{
    if (size <= sizeof(uint32_t)) {
        return false;
    }
    uint32_t len1 = *(uint32_t*)data;

    if (len1 > size - sizeof(len1)) {
        return false;
    }

    data += sizeof(len1);
    size -= sizeof(len1);
    s1 = std::vector<uint8_t>(data, data + len1);
    s2 = std::vector<uint8_t>(data + len1, data + size);
    return true;
}

template <typename T>
static inline T pow(T x, unsigned int p)
{
    if (p == 0) return 1;
    if (p == 1) return x;

    T tmp = pow(x, p / 2);
    if (p % 2 == 0)
        return tmp * tmp;
    else
        return x * tmp * tmp;
}

template <typename T>
std::vector<T> vec_multiply(const std::vector<T>& a, size_t b)
{
    std::vector<T> output;
    while (b--)
        output.insert(output.end(), a.begin(), a.end());

    return output;
}

template <typename T>
void print_seq(const std::string& name, const std::vector<T>& seq)
{
    std::cout << name << " len: " << seq.size() << " content: ";
    for (const auto& ch : seq)
        std::cout << static_cast<uint64_t>(ch) << " ";
    std::cout << std::endl;
}

/*
 * maps every byte into an alphabet of the given size. Raw fuzzer bytes almost never repeat or transpose
 * characters, which are the interesting cases for the Damerau-Levenshtein / OSA / Levenshtein algorithms.
 */
static inline std::vector<uint8_t> reduce_alphabet(const std::vector<uint8_t>& s, uint8_t alphabet_size)
{
    std::vector<uint8_t> out(s);
    for (auto& ch : out)
        ch = static_cast<uint8_t>(ch % alphabet_size);
    return out;
}

/*
 * Derives a string similar to s by applying an edit script, which is read in groups of three bytes
 * (operation, position, argument). Since the distance stays small this exercises banded algorithms
 * with cutoffs, which random independent strings rarely do. Operations are
 * delete / insert / substitute / transpose of characters up to 4 positions apart.
 */
static inline std::vector<uint8_t> apply_edits(const std::vector<uint8_t>& s,
                                               const std::vector<uint8_t>& script)
{
    std::vector<uint8_t> out(s);
    for (size_t i = 0; i + 2 < script.size(); i += 3) {
        size_t pos = out.empty() ? 0 : script[i + 1] % out.size();
        switch (script[i] % 4) {
        case 0:
            if (!out.empty()) out.erase(out.begin() + static_cast<std::ptrdiff_t>(pos));
            break;
        case 1: out.insert(out.begin() + static_cast<std::ptrdiff_t>(pos), script[i + 2]); break;
        case 2:
            if (!out.empty()) out[pos] = script[i + 2];
            break;
        default:
            if (out.size() > 1) {
                size_t other = std::min(out.size() - 1, pos + 1 + script[i + 2] % 4);
                std::swap(out[pos], out[other]);
            }
            break;
        }
    }
    return out;
}

/*
 * Like apply_edits, but applies only 1-5 edits, which are mostly transpositions of characters that are up
 * to 6 positions apart. The resulting distance is small compared to the length, so cutoffs at the real
 * distance give narrow Ukkonen bands, in which transpositions with intermediate edits sit at the band
 * edge. Coverage guided fuzzing can not find band width bugs on its own, since a band that is one cell
 * too narrow executes the same code paths.
 */
static inline std::vector<uint8_t> apply_few_edits(const std::vector<uint8_t>& s,
                                                   const std::vector<uint8_t>& script)
{
    std::vector<uint8_t> out(s);
    if (script.empty()) return out;

    size_t edits = 1 + script[0] % 5;
    for (size_t e = 0, i = 1; e < edits && i + 2 < script.size(); ++e, i += 3) {
        size_t kind = script[i] % 8;
        if (out.size() < 2) break;
        size_t pos = script[i + 1] % (out.size() - 1);
        if (kind < 5) {
            size_t other = std::min(out.size() - 1, pos + 1 + script[i + 2] % 6);
            std::swap(out[pos], out[other]);
        }
        else if (kind == 5) {
            out.erase(out.begin() + static_cast<std::ptrdiff_t>(pos));
        }
        else if (kind == 6) {
            out.insert(out.begin() + static_cast<std::ptrdiff_t>(pos), script[i + 2]);
        }
        else {
            out[pos] = script[i + 2];
        }
    }
    return out;
}

/*
 * score_cutoffs that sit on the boundaries of the algorithms: right around the real distance (where a
 * band that is one cell too narrow changes the result), around the length difference (smallest valid
 * band), around half the lengths, and the small cutoffs that select mbleven / single word paths.
 */
static inline std::vector<size_t> interesting_cutoffs(size_t reference, size_t len1, size_t len2)
{
    size_t diff = len1 > len2 ? len1 - len2 : len2 - len1;
    size_t maxlen = std::max(len1, len2);
    std::vector<size_t> cutoffs = {reference, reference + 1, diff,        diff + 1,
                                   maxlen,    maxlen + 1,    len1 / 2,    len2 / 2,
                                   std::numeric_limits<size_t>::max()};
    if (reference > 0) cutoffs.push_back(reference - 1);
    if (reference > 1) cutoffs.push_back(reference - 2);
    if (diff > 0) cutoffs.push_back(diff - 1);
    for (size_t i = 0; i < 12; ++i)
        cutoffs.push_back(i);
    return cutoffs;
}

/*
 * Extends s with pseudo random characters until it has at least len characters. The characters are derived
 * from s itself, so inputs stay reproducible for the fuzzer.
 */
static inline std::vector<uint8_t> extend_string(std::vector<uint8_t> s, size_t len)
{
    uint64_t state = 0x9E3779B97F4A7C15ull;
    for (uint8_t ch : s)
        state = (state ^ ch) * 0x100000001B3ull;

    while (s.size() < len) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        s.push_back(static_cast<uint8_t>(state >> 24));
    }
    return s;
}

/* converts the characters to a wider type. Equal characters stay equal, so distances do not change */
template <typename CharT>
static inline std::vector<CharT> widen(const std::vector<uint8_t>& s)
{
    std::vector<CharT> out;
    out.reserve(s.size());
    for (uint8_t ch : s)
        out.push_back(static_cast<CharT>(ch * 16843009ull));
    return out;
}

/*
 * Long strings with few differences. The algorithms for few differences (O(ND)) are only used for strings
 * with at least 256 characters, a small score_cutoff and pointers to the same character type, which the
 * other generators never produce, since the fuzzer inputs are short and passed as iterators. The strings
 * use a small alphabet, so they contain a lot of matching characters, and are derived using both edit
 * script variants.
 */
static inline std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>>
long_similar_pairs(const std::vector<uint8_t>& s1, const std::vector<uint8_t>& script)
{
    std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> pairs;
    for (uint8_t alphabet : {2, 4, 26}) {
        std::vector<uint8_t> base = reduce_alphabet(extend_string(s1, 2048), alphabet);
        pairs.emplace_back(base, apply_few_edits(base, script));
        pairs.emplace_back(base, apply_edits(base, script));
    }
    return pairs;
}
