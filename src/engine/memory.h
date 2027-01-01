// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"
#include "json.h"
#include "link.h"

#include <set>
#include <string>

// Data from memory: what the user remembers about a stretch of time and did not record, such
// as "I have been sleeping well". It is never a data set, so no calculation can come across
// it by accident. Only matchMemory() compares one, and only after the user asked for that.
namespace basset {

struct DataSet;

struct Memory
{
    std::string id;
    std::string text; // in the user's own words
    Day first;
    // The last day, or for one that is still going the day when the user last said so.
    Day last;
    bool stillGoing = false;
    std::string about = {}; // the id of the data set that records the same thing, or empty
    std::string onlyIn = {}; // as in DataSet
    bool shown = true; // on the chart of this project
    bool deleted = false; // it can come back
    std::int64_t record = 0; // which one it is in My data, or 0 while it is not saved
    Json others = {}; // what a newer app saved about it
    Json otherUse = {}; // what a newer app saved about how this project shows it

    bool covers(Day day) const { return !(day < first) && !(last < day); }
};

// What My data says about one, besides its words and dates, and what a project says. An app
// that doesn't know these sees a note, which is never compared either.
Json factsOf(const Memory &memory);
Json useOf(const Memory &memory);
bool isMemory(const Json &facts);
void readFacts(Memory &memory, const Json &facts);
void readUse(Memory &memory, const Json &use);

// The days that a data set says something about.
std::set<Day> daysWithRecords(const DataSet &set, Day until);

// The days of a measure, where the second number is 1 in the time that is remembered and 0
// on other days. Those are days the user said nothing about, which is not a no.
struct MemoryMatch
{
    std::vector<Pair> pairs;
    int inside = 0;
    int others = 0;
    int recorded = 0; // left out, because records are always used instead of memory
};
MemoryMatch matchMemory(const DailyValues &measure, const Memory &memory, const std::set<Day> &recorded,
                        Day from, Day to);
// Whether there is enough on both sides to compare.
bool isEnough(const MemoryMatch &match);

}
