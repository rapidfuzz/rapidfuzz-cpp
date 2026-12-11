#include <iostream>
#include <rapidfuzz/fuzz.hpp>
#include <string>

int main()
{
    std::string a = "aaaa";
    std::string b = "abab";
    std::cout << rapidfuzz::fuzz::ratio(a, b) << std::endl;
}