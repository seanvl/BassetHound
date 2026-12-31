// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

#include <map>
#include <vector>

// Everything as yes or no for each day, so that things with different scales can be
// put side by side: which mixes go together, and which days are different.
namespace basset {

// A day without a record is not in it, and is never treated as no.
using YesDays = std::map<Day, bool>;

// Days that are alike show a pattern when there are at least this many of them, and
// at least this share of them has the same answer. The others then broke the pattern.
constexpr int PatternDays = 5;
constexpr double PatternShare = 0.7;

// Where yes starts for numbers when the user has not said: the middle value, so that
// about half of the days are yes. Where most days have the lowest value, such as none
// at all, it is the lowest one above that. It is a round number.
double suggestedFrom(const DailyValues &values);
// The steps by which that can sensibly be moved.
double sensibleStep(double range);

// The rule of a data set with everything filled in that the user did not choose.
YesRule settled(const Reading &reading, const std::vector<Record> &records);

YesDays yesDays(const std::vector<Record> &records, const Reading &reading);
// For what the app looks up. The rule needs `from`.
YesDays yesDays(const DailyValues &values, const YesRule &rule);

// The days that had the same answer for everything but the first thing.
struct Mix
{
    std::vector<bool> answers; // to each of the others
    std::vector<Day> yes; // the days when the first thing was yes
    std::vector<Day> no;

    int days() const { return static_cast<int>(yes.size() + no.size()); }
    double share() const { return static_cast<double>(yes.size()) / days(); } // of yes
    // The days that went against the pattern of this mix. None if it has no pattern.
    const std::vector<Day> &against() const;
};

struct Mixes
{
    std::vector<Mix> mixes; // the one with the most yes first
    int leftOut = 0; // days without an answer for at least one of the things
};

// Compares the first thing with all of the others, from one day to another, both
// included.
Mixes mixesOf(const YesDays &first, const std::vector<YesDays> &others, Day from, Day to);

}
