// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipe.h"

#include "health.h"
#include "helpers.h"
#include "medication.h"
#include "refresh.h"

#include <algorithm>

using namespace basset;

namespace {
constexpr std::int64_t Hour = 60 * 60 * 1000;

const std::string &builtIn()
{
    static const std::string text = [] {
        std::string whole = textOf(std::string(RECIPES) + "apple-health.json");
        whole.erase(std::remove(whole.begin(), whole.end(), '\r'), whole.end()); // from Git on Windows
        return whole;
    }();
    return text;
}

// The built-in recipe with one text in it replaced by another.
std::string changed(const std::string &from, const std::string &to, std::string text = builtIn())
{
    const auto place = text.find(from);
    CHECK(place != std::string::npos);
    return place == std::string::npos ? text : text.replace(place, from.size(), to);
}

int lineOf(const std::string &part)
{
    const auto place = builtIn().find(part);
    CHECK(place != std::string::npos);
    const auto end = builtIn().begin() + static_cast<std::ptrdiff_t>(place);
    return 1 + static_cast<int>(std::count(builtIn().begin(), end, '\n'));
}

Recipe read(const std::string &text)
{
    std::vector<RecipeMistake> mistakes;
    const auto recipe = Recipe::read(text, mistakes);
    SAME(mistakes.empty() ? "" : mistakes.front().title + " " + mistakes.front().fix, "");
    return recipe.value_or(Recipe());
}

// "line: what is wrong; how to fix it" for each mistake.
std::string mistakesIn(const std::string &text)
{
    std::vector<RecipeMistake> mistakes;
    const auto recipe = Recipe::read(text, mistakes);
    SAME(recipe.has_value(), mistakes.empty());
    std::string found;
    for (const auto &mistake : mistakes)
        found += std::to_string(mistake.line) + ": " + mistake.title + " " + mistake.fix + "\n";
    return found;
}

// Two nights, two days of steps, moods of both kinds and a few doses.
HealthRecords health()
{
    HealthRecords records;
    records.today = Day(20010);
    const auto at = [](int day, double hour) {
        return HealthRecords::Moment{static_cast<std::int64_t>((day * 24 + hour) * static_cast<double>(Hour)), 0};
    };
    records.moods = {{at(20001, 9), 0.5, false}, {at(20001, 21), -0.5, true}};
    // From 7 PM to 3 AM, and two hours of it from a second device.
    records.sleep = {{at(20001, 19), at(20002, 3)}, {at(20002, 0), at(20002, 2)}, {at(20010, 1), at(20010, 7)}};
    records.steps = {{Day(20001), 1234.5}, {Day(20010), 10}};
    records.doses = {{at(20001, 8), "Example 10 mg Tablet", 1, false},
                     {at(20002, 8), "Example 20 mg Tablet", 1, false},
                     {at(20003, 8), "Example 20 mg Tablet", 1, true}};
    return records;
}

// What a recipe makes of the records, with one line for each item.
std::string resultOf(const Recipe &recipe)
{
    FileError error;
    const auto draft = readHealth(health(), recipe, error);
    std::string text = error.title;
    for (const DataSet &set : draft.dataSets()) {
        text += set.column + "=" + set.reading.name + ":";
        for (const Record &record : set.records)
            text += " " + std::to_string(record.when.day.number() - 20000) + "/" + record.text;
        text += "\n";
    }
    return text;
}

void builtInRecipe()
{
    const Recipe recipe = read(builtIn());
    SAME(recipe.source, "Apple Health");
    SAME(recipe.version, 1);
    CHECK(recipe.mood && recipe.sleep && recipe.steps && recipe.medications);
    // These follow the app, so nothing about them has to be saved with the data.
    CHECK(recipe.mood->yes.isEmpty());
    CHECK(recipe.mood->groups.empty());
    CHECK(recipe.sleep->yes.isEmpty());
    SAME(recipe.sleep->dayStartsAt, 18 * 60);
    CHECK(!recipe.sleep->askWhenChanged && !recipe.steps->askWhenChanged);
    CHECK(recipe.mood->askWhenChanged && recipe.medications->askWhenChanged);
    // Data without a recipe, such as from a file, is worked out in the same way.
    const DoseRules usual;
    const DoseRules &doses = recipe.medications->choices.doses;
    CHECK(doses.gap == usual.gap && doses.late == usual.late);
    SAME(doses.weeklyLastsThroughOneMissed, usual.weeklyLastsThroughOneMissed);
    SAME(doses.breakGaps, usual.breakGaps);
    SAME(doses.breakDays, usual.breakDays);
    SAME(resultOf(recipe), "Mood=Mood: 1/0.5 1/-0.5\nSleep=Sleep: 2/8\nSteps=Steps: 1/1235\n"
                           "Example=Example: 1/10 mg 2/20 mg 3/skipped\n");
}

// Each change does what it says, and nothing else.
void changes()
{
    const auto sleep = [](const std::string &line) {
        return "Mood=Mood: 1/0.5 1/-0.5\n" + line + "\nSteps=Steps: 1/1235\n"
            + "Example=Example: 1/10 mg 2/20 mg 3/skipped\n";
    };
    // Sleep counts by when it starts, and 7 PM is before a night that starts at 8 PM.
    SAME(resultOf(read(changed("\"18:00\"", "\"20:00\""))), sleep("Sleep=Sleep: 1/8"));
    SAME(resultOf(read(changed("the day it ends", "the day it starts"))), sleep("Sleep=Sleep: 1/8"));
    SAME(resultOf(read(changed("count once", "add up"))), sleep("Sleep=Sleep: 2/10"));
    SAME(resultOf(read(changed("\"hours\"", "\"minutes\""))), sleep("Sleep=Sleep: 2/480"));
    SAME(resultOf(read(changed("\"leave out\"", "\"bring in\""))), sleep("Sleep=Sleep: 2/8 10/6"));
    // Another name is only what the user sees.
    SAME(resultOf(read(changed("\"name\": \"Sleep\"", "\"name\": \"Nights\""))), sleep("Sleep=Nights: 2/8"));

    SAME(resultOf(read(changed("[\"daily\", \"momentary\"]", "[\"daily\"]"))).substr(0, 20), "Mood=Mood: 1/-0.5\nSl");
    const std::string apart = resultOf(read(changed("\"joinStrengths\": true", "\"joinStrengths\": false")));
    CHECK(apart.find("Example 10 mg Tablet: 1/10 mg\n") != std::string::npos);
    const std::string taken = resultOf(read(changed("[\"taken\", \"skipped\"]", "[\"taken\"]")));
    CHECK(taken.find("Example: 1/10 mg 2/20 mg\n") != std::string::npos);
}

void doses()
{
    DataSet set;
    set.source = "Apple Health";
    set.reading.kind = Kind::Medication;
    for (const int day : {0, 7, 14, 24})
        set.records.push_back({{Day(day)}, "5 mg"});
    const auto takenOn = [&set](const Recipe &recipe) {
        follow(recipe, set);
        int taken = 0;
        for (const auto &[day, isTaken] : takenDays(courseOf(set.records, set.reading), Day(0), Day(30)))
            taken += isTaken > 0 ? 1 : 0;
        return taken;
    };
    SAME(takenOn(read(builtIn())), 31);
    const std::string strict = changed("\"weeklyLastsThroughOneMissed\": true", "\"weeklyLastsThroughOneMissed\": false");
    SAME(takenOn(read(strict)), 31);
    SAME(takenOn(read(changed("\"half the time between doses\"", "0", strict))), 28);
    // A recipe from before that setting follows the usual rule.
    SAME(takenOn(read(changed("        \"weeklyLastsThroughOneMissed\": true,\n", "",
                              changed("\"half the time between doses\"", "0")))), 31);
    SAME(takenOn(read(changed("\"worked out from the doses\"", "2",
                              changed("\"half the time between doses\"", "0")))), 8);
    // Data from elsewhere keeps its own rules.
    set.source = "a file";
    follow(read(builtIn()), set);
    CHECK(set.reading.medication.doses.gap.has_value());
}

void news()
{
    Project project;
    FileError error;
    HealthRecords records = health();
    project.dataSets = readHealth(records, healthRecipe(), error).dataSets();
    for (DataSet &set : project.dataSets) {
        set.id = set.column;
        set.source = "Apple Health";
    }
    records.steps[0].count = 2000;
    const auto look = [&](const Recipe &recipe) {
        return lookForNews(project, readHealth(records, recipe, error), recipe);
    };
    SAME(look(healthRecipe()).questions.size(), 0u);
    std::string asking = changed("use the new figure", "ask");
    asking = changed("use the new figure", "ask", asking);
    SAME(look(read(asking)).questions.size(), 1u);

    // Projects that use the same data go by the most careful recipe.
    const Recipe &usual = healthRecipe();
    const Recipe longer = read(changed("30 minutes", "90 minutes"));
    const Recipe shorter = read(changed("30 minutes", "5 minutes"));
    CHECK(!mostCareful(usual, {usual, usual}).steps->askWhenChanged);
    CHECK(mostCareful(usual, {usual, read(asking)}).steps->askWhenChanged);
    SAME(mostCareful(usual, {shorter}).mood->sameEntryWithin, 5);
    SAME(mostCareful(usual, {shorter, usual}).mood->sameEntryWithin, 30);
    SAME(mostCareful(usual, {longer, shorter}).mood->sameEntryWithin, 90);
    SAME(mostCareful(usual, {}).mood->sameEntryWithin, 30);
    Recipe without = shorter; // then the built-in rules count
    without.mood.reset();
    SAME(mostCareful(usual, {without}).mood->sameEntryWithin, 30);
}

void mistakes()
{
    const auto at = [](const std::string &part) { return std::to_string(lineOf(part)) + ": "; };
    SAME(mistakesIn(changed("\"overlaps\"", "\"overlap\"")),
         at("\"workOut\": {\n        \"leaveOut\"")
             + "\u201coverlaps\u201d is missing in \u201cworkOut\u201d. Add it, or copy it from the built-in recipe.\n"
             + at("\"overlaps\"") + "The app doesn't know the setting \u201coverlap\u201d in \u201cworkOut\u201d. "
                                    "Did you mean \u201coverlaps\u201d?\n");
    SAME(mistakesIn(changed("\"weeklyLastsThroughOneMissed\": true", "\"weeklyLastsThroughOneMissed\": \"yes\"")),
         at("\"weeklyLastsThroughOneMissed\"") + "\u201cweeklyLastsThroughOneMissed\u201d is \u201cyes\u201d. "
                                                 "Write true or false, without quotation marks.\n");
    SAME(mistakesIn(changed("\"18:00\"", "\"6 PM\"")),
         at("\"18:00\"") + "\u201cdayStartsAt\u201d is \u201c6 PM\u201d. Write a time such as \u201c18:00\u201d.\n");
    SAME(mistakesIn(changed("\"count once\"", "\"twice\"")),
         at("\"count once\"") + "\u201coverlaps\u201d is \u201ctwice\u201d. "
                                  "Write \u201ccount once\u201d or \u201cadd up\u201d.\n");
    SAME(mistakesIn(changed("\"18:00\",", "\"18:00\"")).substr(0, 4), at("\"countsFor\"").substr(0, 4));
    // Two at once, in the order of the file.
    const std::string two = mistakesIn(changed("\"count once\"", "1", changed("\"18:00\"", "true")));
    SAME(std::count(two.begin(), two.end(), '\n'), 2);
    CHECK(two.find(at("\"18:00\"")) < two.find(at("\"count once\"")));
    SAME(mistakesIn(changed("\"name\": \"Sleep\"", "\"name\": \"Sleep\", \"name\": \"Nap\"")),
         at("\"name\": \"Sleep\"") + "\u201cname\u201d is there twice in \u201citems\u201d. Take one of them out.\n");
    CHECK(!mistakesIn(changed("\"00:00\"", "\"04:30\"")).empty());
    SAME(mistakesIn(changed("\"00:00\"", "\"04:00\"")), "");
    // What a person entered is never replaced without a question.
    CHECK(!mistakesIn(changed("\"whenChanged\": \"ask\"", "\"whenChanged\": \"use the new figure\"")).empty());
    SAME(mistakesIn(changed("\"recipeFormat\": 1", "\"recipeFormat\": 2, \"new\": 1")),
         at("\"recipeFormat\"") + "This recipe needs a newer version of the app. "
                                    "Update the app. The file stays as it is.\n");
    for (const char *text : {"", "{}", "[]", "1", "{\"items\": [1, {}]}", "{\"items\": {\"a\": 1}}"})
        CHECK(!mistakesIn(text).empty());
    SAME(mistakesIn(std::string(300 * 1024, ' ')).substr(0, 3), "0: ");
    SAME(mistakesIn(changed("\"license\"", "\"note\": \"my own words\", \"license\"")), "");
}

// A recipe can say what the data is, but not something else than it is.
void whatTheDataIs()
{
    const auto with = [](const std::string &id, const std::string &data) {
        return changed("\"id\": \"" + id + "\",", "\"id\": \"" + id + "\", \"data\": " + data + ",");
    };
    const std::string steps = R"({"type": "number", "addsUp": "yes", "timing": "whole day", "emptyDay": "unknown"})";
    SAME(mistakesIn(with("steps", steps)), "");
    SAME(mistakesIn(with("sleep", changed("whole day", "span", steps))), "");
    SAME(mistakesIn(with("mood", changed("whole day", "moment", changed("yes", "no", steps)))), "");
    SAME(mistakesIn(with("medications", R"({"type": "number", "addsUp": "yes", "timing": "moment"})")), "");
    SAME(mistakesIn(with("steps", changed("yes", "no", steps))),
         std::to_string(lineOf("\"id\": \"steps\"")) + ": \u201caddsUp\u201d is \u201cno\u201d. "
             "The app takes the total of a day, so it has to add up. Write \u201cyes\u201d.\n");
    CHECK(!mistakesIn(with("mood", changed("whole day", "moment", steps))).empty());
    CHECK(!mistakesIn(with("steps", changed("unknown", "none", steps))).empty());
    CHECK(!mistakesIn(with("steps", "{}")).empty());
    CHECK(!mistakesIn(with("steps", "1")).empty());
}

// Whatever is missing or of another type is a mistake, and never a crash.
void anythingElse()
{
    const auto whole = Json::read(builtIn());
    CHECK(whole.has_value());
    for (std::size_t i = 0; i < builtIn().rfind('}'); i += 7) {
        std::vector<RecipeMistake> found;
        CHECK(!Recipe::read(std::string_view(builtIn()).substr(0, i), found));
        CHECK(found.size() == 1);
    }
    std::size_t start = 0;
    while ((start = builtIn().find(": ", start)) != std::string::npos) {
        start += 2;
        const auto end = builtIn().find_first_of(",\n", start);
        for (const char *other : {"null", "-1", "[[]]", "{}"}) {
            std::vector<RecipeMistake> found;
            Recipe::read(builtIn().substr(0, start) + other + builtIn().substr(end), found);
        }
    }
}
}

int main()
{
    builtInRecipe();
    changes();
    doses();
    news();
    mistakes();
    whatTheDataIs();
    anythingElse();
    return report();
}
