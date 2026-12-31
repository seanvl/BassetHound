// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// The user's own groups of moods.

#include "groups.h"
#include "helpers.h"
#include "project.h"
#include "wholeproject.h"

using namespace basset;

static std::string shape(const std::vector<MoodGroup> &groups)
{
    std::string text;
    for (std::size_t i = 0; i < groups.size(); ++i)
        text += groups[i].name + ":" + std::to_string(topLevel(groups, i)) + ".." + std::to_string(groups[i].from) + " ";
    return text;
}

static void splittingAndJoining()
{
    auto groups = suggestedGroups();
    CHECK(areWhole(groups));
    SAME(shape(groups), "Good days:3..1 Okay days:0..0 Rough days:-1..-3 ");
    splitGroup(groups, 1, 0); // one level can't be split
    splitGroup(groups, 0, 3); // nothing would be left above it
    splitGroup(groups, 0, -2); // not in this group
    splitGroup(groups, 7, 0);
    SAME(groups.size(), 3u);
    splitGroup(groups, 2, -2);
    SAME(shape(groups), "Good days:3..1 Okay days:0..0 Rough days:-1..-1 :-2..-3 "); // needs a name
    splitGroup(groups, 0, 1);
    SAME(shape(groups), "Good days:3..2 Slightly Pleasant:1..1 Okay days:0..0 Rough days:-1..-1 :-2..-3 ");
    CHECK(areWhole(groups));
    joinGroups(groups, 3);
    joinGroups(groups, 0);
    joinGroups(groups, 2); // there is none after it
    SAME(shape(groups), "Good days:3..1 Okay days:0..0 Rough days:-1..-3 ");
    joinGroups(groups, 1);
    joinGroups(groups, 0); // two are left
    SAME(shape(groups), "Good days:3..1 Okay days:0..-3 ");

    CHECK(!areWhole({}));
    CHECK(!areWhole({{"All", -3}}));
    CHECK(!areWhole({{"A", 1}, {"B", 1}, {"C", -3}}));
    CHECK(!areWhole({{"A", 1}, {"B", -2}}));
}

static void sorting()
{
    const auto groups = suggestedGroups();
    SAME(groupOf(groups, 1), 0u);
    SAME(groupOf(groups, 0.02), 0u); // good days are the same ones as in the view as yes or no
    SAME(groupOf(groups, 0), 1u);
    SAME(groupOf(groups, -0.3), 2u);
    SAME(groupOf(groups, -1), 2u);
    CHECK(sideOf(groups, 0) > 0 && sideOf(groups, 1) == 0 && sideOf(groups, 2) < 0);
    const auto days = daysAtLevels({{Day(1), 1}, {Day(2), 0.9}, {Day(3), 0}, {Day(4), -1}});
    SAME(days[6], 2);
    SAME(days[3], 1);
    SAME(days[0], 1);
}

static void saving()
{
    Reading mood;
    mood.name = "Mood";
    mood.kind = Kind::Mood;
    mood.groups = {{"Bright", 2}, {"The rest", -3}};
    Project project{"p", "Mine", "d", "", {{"d", mood, {}, {}, {}, {}}}, {}, {}, false, {}};
    CHECK(project.shownView() == View::OverTime);
    project.view = View::Groups;
    const std::string text = writeProject(project);
    const auto loaded = readProject(text);
    CHECK(loaded.has_value());
    SAME(writeProject(*loaded), text);
    SAME(shape(loaded->dataSets[0].reading.groups), "Bright:3..2 The rest:1..-3 ");
    CHECK(loaded->shownView() == View::Groups);

    // Without groups, or with another measure, there has to be another view.
    project.dataSets[0].reading.groups.clear();
    CHECK(project.shownView() == View::OverTime);
    project.dataSets[0].reading.kind = Kind::YesNo;
    CHECK(project.shownView() == View::YesNo);

    // What this app can't use, and what a newer one adds, is written back.
    const auto again = [](const std::string &groups) {
        const auto kept = readProject(R"({"format":1,"id":"p","dataSets":[{"id":"d","kind":"mood","combine":"last",)"
                                        R"("records":[],"groups":)" + groups + "}]}");
        CHECK(kept.has_value());
        const Json json = *Json::read(writeProject(*kept));
        SAME(json["dataSets"].at(0)["groups"].write(), groups);
        return kept->dataSets[0].reading.groups.size();
    };
    SAME(again(R"([{"name":"A","from":1,"color":"red"},{"name":"B","from":-3}])"), 2u);
    SAME(again(R"([{"name":"A","from":0.5},{"name":"B","from":-3}])"), 0u);
    SAME(again(R"({"by":"month"})"), 0u);
}

int main()
{
    splittingAndJoining();
    sorting();
    saving();
    return report();
}
