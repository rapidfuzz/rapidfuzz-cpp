#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <random>
#include <type_traits>
#include <vector>

/*
 * Helpers to generate pairs of strings with few differences. The algorithms for few differences are only
 * used for pointers to the same integral type and strings of at least a few hundred characters, so the
 * tests compare the pointer based API against the iterator based API, which always uses the
 * bit-parallel algorithms.
 */

/* base value of the generated characters; avoids truncating constant casts for narrow types */
template <typename CharT>
CharT string_base(std::true_type /* single byte */)
{
    return static_cast<CharT>('a');
}

template <typename CharT>
CharT string_base(std::false_type)
{
    return static_cast<CharT>(0x1000);
}

template <typename CharT>
CharT string_base()
{
    return string_base<CharT>(std::integral_constant<bool, sizeof(CharT) == 1>());
}

template <typename CharT>
std::vector<CharT> random_string(size_t len, size_t alphabet, std::mt19937_64& gen)
{
    /* spread the characters, so wide types do not only contain small values */
    const CharT base = string_base<CharT>();
    std::vector<CharT> res(len);
    for (auto& ch : res)
        ch = static_cast<CharT>(static_cast<int64_t>(base) + static_cast<int64_t>(gen() % alphabet));
    return res;
}

template <typename CharT>
std::vector<CharT> periodic_string(size_t len, size_t period, size_t alphabet, std::mt19937_64& gen)
{
    std::vector<CharT> unit = random_string<CharT>(period, alphabet, gen);
    std::vector<CharT> res(len);
    for (size_t i = 0; i < len; ++i)
        res[i] = unit[i % period];
    return res;
}

/* random insertions, deletions and substitutions */
template <typename CharT>
std::vector<CharT> mutate_string(std::vector<CharT> s, size_t edits, size_t alphabet, std::mt19937_64& gen)
{
    const CharT base = string_base<CharT>();
    for (size_t i = 0; i < edits; ++i) {
        size_t pos = gen() % (s.empty() ? 1 : s.size());
        CharT ch = static_cast<CharT>(static_cast<int64_t>(base) + static_cast<int64_t>(gen() % alphabet));
        switch (gen() % 3) {
        case 0: s.insert(s.begin() + static_cast<std::ptrdiff_t>(pos), ch); break;
        case 1:
            if (!s.empty()) s.erase(s.begin() + static_cast<std::ptrdiff_t>(pos));
            break;
        default:
            if (!s.empty()) s[pos] = ch;
            break;
        }
    }
    return s;
}

/* calls f for strings with no, few, and many differences (above and below the limits of the dispatch) */
template <typename CharT>
void for_each_similar_pair(const std::function<void(const std::vector<CharT>&, const std::vector<CharT>&)>& f)
{
    std::mt19937_64 gen(1234);
    for (size_t len : {size_t(300), size_t(1000), size_t(4000)}) {
        for (size_t alphabet : {size_t(2), size_t(4), size_t(26)}) {
            for (int periodic = 0; periodic < 2; ++periodic) {
                for (size_t edits :
                     {size_t(0), size_t(1), size_t(3), len / 200, len / 100, len / 30, len / 4})
                {
                    auto s1 = periodic ? periodic_string<CharT>(len, 3, alphabet, gen)
                                       : random_string<CharT>(len, alphabet, gen);
                    f(s1, mutate_string(s1, edits, alphabet, gen));
                }
            }
        }
    }

    /* unrelated strings, strings of very different length and empty strings */
    auto s1 = random_string<CharT>(1000, 4, gen);
    f(s1, random_string<CharT>(1000, 4, gen));
    f(s1, random_string<CharT>(300, 4, gen));
    f(s1, std::vector<CharT>());
    f(std::vector<CharT>(), s1);
    f(s1, s1);
}

/* score cutoffs around the interesting values */
inline std::vector<size_t> cutoffs_around(size_t value)
{
    std::vector<size_t> res = {0, value / 2, value, value + 1, 2 * value + 1, SIZE_MAX};
    if (value > 0) res.push_back(value - 1);
    return res;
}
