// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

#include <optional>
#include <vector>

// Whether two data sets move together.
namespace basset {

struct Pair
{
    Day day; // the day in the first set
    double first = 0;
    double second = 0;
};

struct Matched
{
    std::vector<Pair> pairs; // only days where both sets have a value
    int leftOut = 0; // days in the range where at least one of them has none
};

// Matches two sets day by day, from one day to another, both included. With a
// shift of 1, each day in the first set is matched to the day before in the
// second, which tests whether the first follows it.
Matched match(const DailyValues &first, const DailyValues &second, Day from, Day to, int shift = 0);

// Both are from -1 to 1. Nothing with fewer than 3 pairs, or when either side
// never changes.
std::optional<double> pearson(const std::vector<Pair> &pairs);
std::optional<double> spearman(const std::vector<Pair> &pairs); // compares rank order

// MayBeChance is for two sets that did move together, but so slowly that two unrelated
// ones often would as well.
enum class Verdict { NotEnoughData, NoClearLink, MayBeChance, Link, StrongLink };

struct Answer
{
    Verdict verdict = Verdict::NotEnoughData;
    std::optional<double> correlation;
    int days = 0; // matched days
    int moreNeeded = 0; // days still missing, when there is not enough data
};

// Fewer than 30 matched days is never enough for an answer (rule of thumb from
// the requirements). A link has to be at least 0.2, and larger than chance alone
// would often give for that many days. Days that are much like the day before count for
// less, and where both sets rose or fell all along, the link has to show without that too.
// This one compares numbers, with pearson().
Answer answer(const std::vector<Pair> &pairs);

// The average of the first set on the days when the second was in its lowest,
// middle and highest third. Equal values always land in the same group.
struct Group
{
    double average = 0;
    int days = 0;
};
std::vector<Group> thirds(const std::vector<Pair> &pairs);
// The same for days when the second was below a limit, and for the other days.
// It suits rain and snow, where most days have none.
std::vector<Group> halves(const std::vector<Pair> &pairs, double limit);
// The same for categories, where the second number says which one it was, from 0.
std::vector<Group> byCategory(const std::vector<Pair> &pairs, std::size_t categories);

// How much the first set differs from one category to another: 0 is not at all, and 1
// when nothing else makes it change. With two categories it is the size of Pearson's
// figure. Nothing in the same cases, or when there is only one category.
std::optional<double> correlationRatio(const std::vector<Pair> &pairs, const std::vector<Group> &groups);
// The same answer for categories, with correlationRatio(). Chance alone gives more when
// there are more of them, so then more is needed.
Answer answer(const std::vector<Pair> &pairs, const std::vector<Group> &groups);

}
