// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "csv.h"

#include "text.h"

#include <algorithm>
#include <array>

namespace basset {

// The separator that appears most often in the first line, outside quotes.
static char findSeparator(std::string_view text)
{
    constexpr std::string_view candidates = ",;\t|";
    std::array<int, 4> counts{};
    bool quoted = false;
    bool started = false;
    for (const char c : text) {
        if (c == '"')
            quoted = !quoted;
        else if (!quoted && started && (c == '\n' || c == '\r'))
            break;
        else if (const auto i = candidates.find(c); i != candidates.npos && !quoted)
            ++counts[i];
        started = started || !trimmed({&c, 1}).empty();
    }
    const auto best = std::max_element(counts.begin(), counts.end());
    return *best == 0 ? ',' : candidates[static_cast<std::size_t>(best - counts.begin())];
}

CsvTable readCsv(std::string_view text)
{
    CsvTable table;
    table.separator = findSeparator(text);

    CsvRow row;
    row.line = 1;
    std::string cell;
    std::size_t rowStart = 0;
    int line = 1;
    int quoteLine = 0; // where the open quote started, or 0 outside quotes
    bool hasNames = false;

    const auto endCell = [&] {
        row.cells.emplace_back(trimmed(cell));
        cell.clear();
    };
    const auto endRow = [&](std::size_t end) {
        endCell();
        const bool blank = std::all_of(row.cells.begin(), row.cells.end(),
                                       [](const std::string &c) { return c.empty(); });
        if (!blank && !hasNames) {
            table.names = std::move(row.cells);
            hasNames = true;
        } else if (!blank) {
            row.text = text.substr(rowStart, end - rowStart);
            table.rows.push_back(std::move(row));
        }
        row = {};
    };

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoteLine) {
            if (c == '"' && i + 1 < text.size() && text[i + 1] == '"') {
                cell += '"';
                ++i;
            } else if (c == '"') {
                quoteLine = 0;
            } else {
                line += c == '\n';
                cell += c;
            }
        } else if (c == '"' && trimmed(cell).empty()) {
            cell.clear();
            quoteLine = line;
        } else if (c == table.separator) {
            endCell();
        } else if (c == '\n' || c == '\r') {
            endRow(i);
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
            row.line = ++line;
            rowStart = i + 1;
        } else {
            cell += c;
        }
    }
    table.unclosedQuoteLine = quoteLine;
    endRow(text.size());
    return table;
}

}
