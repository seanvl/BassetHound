// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "check.h"
#include "importer.h"
#include "link.h"

#include <fstream>
#include <iterator>

// Reads a file that has nothing wrong with it as a whole.
inline basset::ImportDraft readFile(std::string_view bytes)
{
    basset::FileError error;
    auto draft = basset::ImportDraft::read(bytes, error);
    SAME(error.title, "");
    return draft;
}

// The text of a file in the samples folder.
inline std::string sample(const std::string &name)
{
    std::ifstream file(SAMPLES + name, std::ios::binary);
    CHECK(file.good());
    return {std::istreambuf_iterator<char>(file), {}};
}

inline std::vector<basset::Pair> pairsOf(const std::vector<double> &x, const std::vector<double> &y)
{
    std::vector<basset::Pair> pairs;
    for (std::size_t i = 0; i < x.size(); ++i)
        pairs.push_back({basset::Day(int(i)), x[i], y[i]});
    return pairs;
}
