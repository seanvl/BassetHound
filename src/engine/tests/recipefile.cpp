// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "recipefile.h"

#include "helpers.h"
#include "recipe.h"

#include <algorithm>

using namespace basset;

namespace {
const std::string &builtIn()
{
    static const std::string text = [] {
        std::string whole = textOf(std::string(RECIPES) + "apple-health.json");
        whole.erase(std::remove(whole.begin(), whole.end(), '\r'), whole.end()); // from Git on Windows
        return whole;
    }();
    return text;
}

std::string changed(const std::string &from, const std::string &to, std::string text = builtIn())
{
    const auto place = text.find(from);
    CHECK(place != std::string::npos);
    return place == std::string::npos ? text : text.replace(place, from.size(), to);
}

// "item|setting|before|after" for each rule.
std::string changesTo(const std::string &text)
{
    std::string found;
    for (const RecipeChange &change : changesIn(Json::read(builtIn()).value_or(Json()), Json::read(text).value_or(Json())))
        found += change.item + "|" + change.setting + "|" + change.before + "|" + change.after + "\n";
    return found;
}

void rules()
{
    SAME(changesTo(builtIn()), "");
    SAME(changesTo(changed("\"18:00\"", "\"20:00\"")), "Sleep|workOut.dayStartsAt|18:00|20:00\n");
    SAME(changesTo(changed("[\"in bed\", \"awake\"]", "[]")), "Sleep|workOut.leaveOut|in bed, awake|\n");
    SAME(changesTo(changed("\"joinStrengths\": true", "\"joinStrengths\": false")),
         "Medications|workOut.joinStrengths|yes|no\n");
    SAME(changesTo(changed("\"weeklyLastsThroughOneMissed\": true", "\"weeklyLastsThroughOneMissed\": false")),
         "Medications|workOut.weeklyLastsThroughOneMissed|yes|no\n");
    SAME(changesTo(changed("        \"weeklyLastsThroughOneMissed\": true,\n", "")), ""); // an older recipe
    SAME(changesTo(changed("\"Okay days\"", "\"So so\"")),
         "Mood|show.groupsToStartWith|Good days (Slightly Pleasant), Okay days (Neutral), Rough days (Very Unpleasant)|"
         "Good days (Slightly Pleasant), So so (Neutral), Rough days (Very Unpleasant)\n");
    SAME(changesTo(changed("\"openOn\": [\"mood\"]", "\"openOn\": [\"sleep\"]")), "|chart.openOn|mood|sleep\n");
    // Names, notes and the author are no rules, and neither is the order.
    SAME(changesTo(changed("\"name\": \"Apple Health\"", "\"name\": \"Mine\"")), "");
    SAME(changesTo(changed("Naps are added.", "Naps too.")), "");
    SAME(changesTo(changed("\"decimals\": 2,\n        \"today\": \"leave out\"", "\"today\": \"leave out\",\n        \"decimals\": 2")), "");

    Json without = Json::object();
    without.set("items", Json::list());
    SAME(changesTo(without.write()).substr(0, 26), "Mood||Mood|\nSleep||Sleep|\n");
    SAME(countsInProject("workOut.dayStartsAt"), true);
    SAME(countsInProject("workOut.today"), false);
}

void checkCopy(const std::string &text, const std::string &name)
{
    const std::string copy = copyOfRecipe(text, name, "me/mine");
    std::vector<RecipeMistake> mistakes;
    const auto recipe = Recipe::read(copy, mistakes);
    SAME(mistakes.empty() ? "" : mistakes.front().title, "");
    if (!recipe)
        return;
    SAME(recipe->id, "me/mine");
    SAME(recipe->name, name);
    SAME(recipe->version, 1);
    SAME(recipe->author, "Me");
    SAME(recipe->copiedFrom, "basset-hound/apple-health");
    SAME(recipe->copiedVersion, 1);
    SAME(changesTo(copy), "");
}

void copies()
{
    checkCopy(builtIn(), "Nights from 8 PM");
    checkCopy(builtIn(), "With \"quotes\", a \\ and \xc3\xa9");
    // Everything else in the file is as it was, with its notes and lines.
    const std::string copy = copyOfRecipe(builtIn(), "Mine", "me/mine");
    const std::string rest = "  \"from\": ";
    SAME(copy.substr(copy.find(rest)), builtIn().substr(builtIn().find(rest)));
    // A copy of a copy still says where it began, and a file without lines is no problem.
    checkCopy(copy, "Another");
    checkCopy(Json::read(builtIn()).value_or(Json()).write(), "From one line");
    checkCopy(changed("\"id\": \"basset-hound/apple-health\"", "\"id\":\n\"basset-hound/apple-health\""), "Two lines");

    const std::string written = writtenOut(Json::read(builtIn()).value_or(Json()));
    SAME(changesTo(written), "");
    CHECK(std::count(written.begin(), written.end(), '\n') > 100);
    SAME(Json::read(written).value_or(Json()).write(), Json::read(builtIn()).value_or(Json()).write());
}
}

int main()
{
    rules();
    copies();
    return report();
}
