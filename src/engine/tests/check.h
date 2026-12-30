// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <cmath>
#include <iostream>

// A very small test helper, so that the engine needs no other library.
inline int failures = 0;

template<typename A, typename B>
void same(const A &actual, const B &expected, const char *what, int line)
{
    if (actual == expected)
        return;
    ++failures;
    std::cerr << "line " << line << ": " << what << "\n  is       " << actual << "\n  expected "
              << expected << '\n';
}

#define SAME(actual, expected) same((actual), (expected), #actual, __LINE__)
#define CHECK(condition) same(bool(condition), true, #condition, __LINE__)
#define NEAR(actual, expected, distance) \
    same(std::abs((actual) - (expected)) <= (distance) ? (expected) : (actual), (expected), #actual, __LINE__)

inline int report()
{
    std::cout << (failures ? "Some checks failed\n" : "All checks passed\n");
    return failures ? 1 : 0;
}
