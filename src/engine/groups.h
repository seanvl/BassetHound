// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

#include <array>

// The user's own groups of moods, such as good, okay and rough days. They are only
// another way to look at a mood, so no record ever changes.
namespace basset {

std::vector<MoodGroup> suggestedGroups();

// Whether they cover all seven levels, in order and without a gap, with at least two of them.
bool areWhole(const std::vector<MoodGroup> &groups);

// Which of them a mood from -1 to 1 is in. They have to be whole.
std::size_t groupOf(const std::vector<MoodGroup> &groups, double mood);
// The highest and lowest level in one of them.
int topLevel(const std::vector<MoodGroup> &groups, std::size_t group);
// Above 0 for a group of mostly pleasant moods, and below 0 for mostly unpleasant ones.
int sideOf(const std::vector<MoodGroup> &groups, std::size_t group);

// Splits a group in two, so that `level` is the highest one of the new group. Nothing
// happens if that is not inside the group.
void splitGroup(std::vector<MoodGroup> &groups, std::size_t group, int level);
// Joins a group with the one after it, and keeps its name. The last two stay apart.
void joinGroups(std::vector<MoodGroup> &groups, std::size_t group);

// The days at each level, from -3 to 3.
std::array<int, 7> daysAtLevels(const DailyValues &moods);

}
