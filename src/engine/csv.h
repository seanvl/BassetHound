// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace basset {

struct CsvRow
{
    int line = 0; // where the row starts in the file, counting from 1
    std::string text; // the row as it was written
    std::vector<std::string> cells; // trimmed

    // The cell, or nothing if the row is too short.
    std::string_view cell(std::size_t column) const
    {
        return column < cells.size() ? std::string_view(cells[column]) : std::string_view();
    }
};

// A CSV file split into rows and cells, before anyone decides what they mean.
struct CsvTable
{
    std::vector<std::string> names; // the column names, from the first line
    std::vector<CsvRow> rows; // rows without anything in them are left out
    char separator = ',';
    int unclosedQuoteLine = 0; // the line of a quote that never ends, or 0
};

// Finds out whether the file uses commas, semicolons, tabs or upright bars.
CsvTable readCsv(std::string_view text);

}
