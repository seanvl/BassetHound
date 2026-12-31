// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "groups.h"

namespace basset {

std::vector<MoodGroup> suggestedGroups()
{
    return {{"Good days", 1}, {"Okay days", 0}, {"Rough days", -3}};
}

bool areWhole(const std::vector<MoodGroup> &groups)
{
    if (groups.size() < 2 || groups.front().from > 3 || groups.back().from != -3)
        return false;
    for (std::size_t i = 1; i < groups.size(); ++i) {
        if (groups[i].from >= groups[i - 1].from)
            return false;
    }
    return true;
}

std::size_t groupOf(const std::vector<MoodGroup> &groups, double mood)
{
    const int level = moodAnswerLevel(mood);
    std::size_t group = 0;
    while (group + 1 < groups.size() && level < groups[group].from)
        ++group;
    return group;
}

int topLevel(const std::vector<MoodGroup> &groups, std::size_t group)
{
    return group == 0 ? 3 : groups[group - 1].from - 1;
}

int sideOf(const std::vector<MoodGroup> &groups, std::size_t group)
{
    return groups[group].from + topLevel(groups, group);
}

void splitGroup(std::vector<MoodGroup> &groups, std::size_t group, int level)
{
    if (group >= groups.size() || level < groups[group].from || level >= topLevel(groups, group))
        return;
    MoodGroup lower;
    lower.from = groups[group].from;
    // One level has a name already. For more of them the user has to think of one.
    if (lower.from == level)
        lower.name = moodLevelName(level);
    groups[group].from = level + 1;
    groups.insert(groups.begin() + static_cast<std::ptrdiff_t>(group) + 1, std::move(lower));
}

void joinGroups(std::vector<MoodGroup> &groups, std::size_t group)
{
    if (groups.size() < 3 || group + 1 >= groups.size())
        return;
    groups[group].from = groups[group + 1].from;
    groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(group) + 1);
}

std::array<int, 7> daysAtLevels(const DailyValues &moods)
{
    std::array<int, 7> days{};
    for (const auto &[day, mood] : moods)
        ++days[static_cast<std::size_t>(moodAnswerLevel(mood) + 3)];
    return days;
}

}
