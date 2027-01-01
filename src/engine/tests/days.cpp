// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "days.h"

#include "entries.h"
#include "health.h"
#include "helpers.h"
#include "medication.h"

using namespace basset;

namespace {
constexpr std::int64_t Hour = 60 * 60 * 1000;

std::int64_t at(int day, double hour)
{
    return static_cast<std::int64_t>((day * 24 + hour) * static_cast<double>(Hour));
}

// Three nights, one of them begun at 7 PM, and steps at 2 AM and at noon.
HealthRecords health()
{
    HealthRecords records;
    records.today = Day(5);
    records.sleep = {{{at(1, 19), 0}, {at(2, 3), 0}, "core"}, {{at(2, 3), 0}, {at(2, 4), 0}, "awake"},
                     {{at(2, 23), 0}, {at(3, 6), 0}, "deep"}, {{at(3, 22), 0}, {at(4, 6), 0}, "asleep"}};
    for (int day = 1; day < 5; ++day) {
        records.steps.push_back({Day(day), 1100});
        records.stepHours.push_back({{at(day, 2), 0}, 100});
        records.stepHours.push_back({{at(day, 12), 0}, 1000});
    }
    return records;
}

DataSet setOf(const std::string &column)
{
    FileError error;
    for (DataSet &set : readHealth(health(), healthRecipe(), error).dataSets()) {
        set.source = "Apple Health";
        if (set.column == column)
            return set;
    }
    return {};
}

std::string shownBy(const Recipe &recipe, DataSet set)
{
    const auto before = set.records.size();
    auto pieces = piecesOf(health());
    workOut(set, pieces[set.column], Day(5), recipe, healthRecipe());
    SAME(set.records.size(), before);
    std::string text;
    for (const Record &record : set.shown())
        text += std::to_string(record.when.day.number()) + "/" + record.text + " ";
    return text;
}

void sleep()
{
    const DataSet set = setOf("Sleep");
    Recipe recipe = healthRecipe();
    SAME(shownBy(recipe, set), "2/8 3/7 4/8 ");
    // From the pieces that My data keeps come the same days.
    const auto days = daysOf(piecesOf(health())["Sleep"], *recipe.sleep, Day(5));
    SAME(days.size(), set.records.size());
    for (const Record &record : set.records)
        SAME(days.at(record.when.day), record.text);

    recipe.sleep->dayStartsAt = 20 * 60;
    SAME(shownBy(recipe, set), "1/8 3/7 4/8 ");
    recipe.sleep->leaveOut.clear(); // the hour awake starts after 8 PM
    SAME(shownBy(recipe, set), "1/8 2/1 3/7 4/8 ");
    recipe = healthRecipe();
    recipe.sleep->dayItEnds = false; // the last one is over on a day that is not
    SAME(shownBy(recipe, set), "1/8 2/7 3/8 ");

    // What the user says counts, whatever the recipe is.
    recipe = healthRecipe();
    recipe.sleep->leaveOut = {"in bed"};
    SAME(shownBy(recipe, set), "2/9 3/7 4/8 ");
    DataSet changed = set;
    Record better = changed.records[0];
    better.text = "5";
    better.here = true;
    correctEntry(changed, 0, better);
    SAME(shownBy(recipe, changed), "2/5 3/7 4/8 ");
    deleteEntry(changed, 1);
    SAME(shownBy(recipe, changed), "2/5 4/8 ");
    // A figure that only took the place of an older one is no choice of the user.
    changed = set;
    changed.replaced.push_back({{Day(2)}, "7.5"});
    SAME(shownBy(recipe, changed), "2/9 3/7 4/8 ");
    // Days from before there were pieces keep their figure.
    changed = set;
    addEntry(changed, {{Day(-9)}, "6.5"});
    SAME(shownBy(recipe, changed), "-9/6.5 2/9 3/7 4/8 ");
    // The unit is the data's.
    changed = set;
    changed.reading.unit = "minutes";
    SAME(shownBy(recipe, changed), "2/540 3/420 4/480 ");
}

void steps()
{
    const DataSet set = setOf("Steps");
    Recipe recipe = healthRecipe();
    SAME(shownBy(recipe, set), "1/1100 2/1100 3/1100 4/1100 ");
    recipe.steps->dayStartsAt = 4 * 60; // 2 AM belongs to the day before, and the last one isn't over
    SAME(shownBy(recipe, set), "0/100 1/1100 2/1100 3/1100 ");
    // Steps logged here are on top of that.
    DataSet changed = set;
    addEntry(changed, {{Day(1)}, "50", true});
    SAME(shownBy(recipe, changed), "0/100 1/50 1/1100 2/1100 3/1100 ");
    // An import by that recipe gives the same.
    FileError error;
    SAME(readHealth(health(), recipe, error).dataSets().back().records.size(), 4u);
}

void others()
{
    Recipe recipe = healthRecipe();
    DataSet mood;
    mood.source = "Apple Health";
    mood.column = "Mood";
    mood.reading.kind = Kind::Mood;
    mood.records = {{{Day(1), 5}, "0.5"}, {{Day(1), 9}, "-0.5"}, {{Day(2), 5}, "0.1", true}};
    mood.aboutDay = {{Day(1), 9}};
    SAME(shownBy(recipe, mood), "1/0.5 1/-0.5 2/0.1 ");
    recipe.mood->daily = false;
    SAME(shownBy(recipe, mood), "1/0.5 2/0.1 ");
    recipe.mood->daily = true;
    recipe.mood->momentary = false;
    SAME(shownBy(recipe, mood), "1/-0.5 2/0.1 ");

    DataSet doses;
    doses.source = "Apple Health";
    doses.column = "Example";
    doses.reading.kind = Kind::Medication;
    doses.records = {{{Day(1)}, "5 mg"}, {{Day(2)}, "skipped"}};
    recipe.medications->skipped = false;
    SAME(shownBy(recipe, doses), "1/5 mg ");
    doses.source = "a file";
    SAME(shownBy(recipe, doses), "1/5 mg 2/skipped ");
}

// It comes back with the project, and is never lost, also when this app can't follow it.
void isSaved()
{
    Project project;
    project.id = "p";
    project.recipes = {*Json::read(textOf(std::string(RECIPES) + "apple-health.json")), *Json::read("{\"new\": 1}")};
    const auto back = Project::from("p", "P", project.settings());
    CHECK(back && back->recipes.size() == 2);
    SAME(back->settings().write(), project.settings().write());
    std::vector<RecipeMistake> mistakes;
    CHECK(Recipe::read(back->recipes[0].write(), mistakes).has_value());
}
}

int main()
{
    sleep();
    steps();
    others();
    isSaved();
    return report();
}
