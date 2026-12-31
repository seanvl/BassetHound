// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "importer.h"

// Finds out whether a file holds data that a project already has. Only times and
// values count. What the file is called never does.
namespace basset {

// What to do with a column that matches a data set in the project.
enum class Join {
    Ask, // the user has to say
    Separate, // a new data set of its own
    KeepOld, // add what is new; where a value differs, keep the project's
    UseNew, // add what is new; where a value differs, take the file's
};

// The records of a column next to those of a data set.
struct Overlap
{
    int same = 0; // the same value at the same time
    int added = 0; // only in the file
    int changed = 0; // a different value at the same time
    int turns = 0; // how often the value changes from one shared record to the next
    bool outside = false; // all of the file's records are before or after the data set's
    bool fits = true; // the data set's reading makes sense of every value in the file

    // The first one that differs.
    When when;
    std::string oldText;
    std::string newText;

    bool nothingNew() const { return added == 0 && changed == 0; }
};

// Both lists of records are in order of time. `reading` is how the file's column
// is read. With `untilChanged`, stops at the first value that differs.
Overlap compare(const DataSet &set, const std::vector<Record> &records, const Reading &reading,
                bool untilChanged = false);

// Adds the file's records to the data set. Records that only the data set has
// always stay, and values that give way to the file's go to `replaced`.
void addTo(DataSet &set, const std::vector<Record> &records, const Reading &reading, Join join);
// Adds the times that are not there yet to set.aboutDay.
void addAboutDay(DataSet &set, const std::vector<When> &times);

struct Match
{
    std::size_t set = 0; // the position in the project
    Overlap overlap;
    Join join = Join::Separate; // the suggestion
};

// For each column of the file, the data set it goes with, if there is one. No two
// columns get the same data set.
std::vector<std::optional<Match>> findMatches(const ImportDraft &draft, const std::vector<DataSet> &sets);

}
