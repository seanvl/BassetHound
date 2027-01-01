// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "days.h"

#include "groups.h"
#include "medication.h"
#include "recipefile.h"
#include "text.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <set>

namespace basset {
namespace {
constexpr std::int64_t Minute = 60 * 1000;
constexpr std::int64_t Hour = 60 * Minute;
constexpr std::int64_t FullDay = 24 * Hour;

bool isSame(const DailyRecipe &a, const DailyRecipe &b)
{
    return a.dayStartsAt == b.dayStartsAt && a.dayItEnds == b.dayItEnds && a.overlapsOnce == b.overlapsOnce
        && a.decimals == b.decimals && std::set<std::string>(a.leaveOut.begin(), a.leaveOut.end())
               == std::set<std::string>(b.leaveOut.begin(), b.leaveOut.end());
}

template<typename T>
bool isSame(const T &a, const T &b)
{
    return a == b;
}

bool isSame(const YesRule &a, const YesRule &b)
{
    return a.from == b.from && a.below == b.below && a.words == b.words && a.yes == b.yes && a.no == b.no;
}

bool isSame(const std::vector<MoodGroup> &a, const std::vector<MoodGroup> &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const MoodGroup &one, const MoodGroup &other) {
        return one.name == other.name && one.from == other.from;
    });
}

void workOutDays(DataSet &set, const std::vector<Piece> &pieces, std::optional<Day> until, DailyRecipe own,
                 const DailyRecipe &builtIn)
{
    if (isSame(own, builtIn))
        return;
    // The unit belongs to the data, and is the same in every project.
    own.unitsInHour = set.reading.unit == "minutes" ? 60 : builtIn.unitsInHour;
    std::map<Day, std::string> days;
    std::set<Day> known; // whose figure the pieces are behind
    // The source's own figure for a whole day is the best one there is.
    const bool isWholeDay = !own.isLength && own.dayStartsAt == 0;
    if (until && !isWholeDay) {
        days = daysOf(pieces, own, *until);
        for (const auto &[day, text] : daysOf(pieces, builtIn, *until))
            known.insert(day);
    }
    std::set<Day> chosen; // where a figure of the source gave way to what the user says
    for (const Record &record : set.replaced)
        chosen.insert(record.when.day);
    std::vector<Record> shown;
    for (const Record &record : set.records) {
        if (record.here || !record.when.isWholeDay()) {
            shown.push_back(record);
            continue;
        }
        chosen.erase(record.when.day); // that one only took the place of an older figure
        if (known.count(record.when.day))
            continue;
        const auto number = set.reading.number(record.text);
        shown.push_back(record);
        if (number)
            shown.back().text = rounded(*number, own.decimals);
    }
    for (const auto &[day, text] : days) {
        const bool isKept = std::any_of(shown.begin(), shown.end(), [&, day = day](const Record &record) {
            return !record.here && record.when.day == day;
        });
        if (!chosen.count(day) && !isKept)
            shown.push_back({{day}, text});
    }
    std::stable_sort(shown.begin(), shown.end(), [](const Record &a, const Record &b) { return a.when < b.when; });
    set.workedOut = std::move(shown);
}

// The columns that the chart can open on, the best first, whatever the recipe calls them.
std::vector<std::string> opensOn(const Recipe &recipe)
{
    std::vector<std::string> columns;
    for (const std::string &id : recipe.openOn) {
        if (recipe.mood && recipe.mood->id == id)
            columns.emplace_back("Mood");
        else if (recipe.sleep && recipe.sleep->id == id)
            columns.emplace_back("Sleep");
        else if (recipe.steps && recipe.steps->id == id)
            columns.emplace_back("Steps");
    }
    return columns;
}

// The first of them that the project has, or null.
const DataSet *firstOf(const std::vector<std::string> &columns, const Recipe &recipe, const Project &project)
{
    for (const std::string &column : columns) {
        for (const DataSet &set : project.dataSets) {
            if (set.source == recipe.source && set.column == column && set.reading.canBeMain())
                return &set;
        }
    }
    return nullptr;
}

// Leaves out what the recipe doesn't read, apart from what was logged here.
template<typename Reads>
void leaveOut(DataSet &set, Reads reads)
{
    std::vector<Record> shown;
    std::copy_if(set.records.begin(), set.records.end(), std::back_inserter(shown),
                 [&](const Record &record) { return record.here || record.health || reads(record); });
    if (shown.size() != set.records.size())
        set.workedOut = std::move(shown);
}
}

std::string rounded(double value, int decimals)
{
    const double steps = std::pow(10, decimals);
    return plain(std::round(value * steps) / steps);
}

std::map<Day, std::string> daysOf(std::vector<Piece> pieces, const DailyRecipe &recipe, Day today)
{
    std::sort(pieces.begin(), pieces.end(), [](const Piece &a, const Piece &b) { return a.start < b.start; });
    // A night from 6 PM on is moved by six hours, so that all of it is on the day it ends.
    const bool isNight = recipe.dayItEnds && recipe.dayStartsAt > 0;
    const std::int64_t shift = (isNight ? FullDay : 0) - recipe.dayStartsAt * Minute;
    std::map<Day, double> sums;
    std::int64_t counted = 0; // up to here, every minute has been counted
    bool any = false;
    for (Piece &piece : pieces) {
        if (std::find(recipe.leaveOut.begin(), recipe.leaveOut.end(), piece.value) != recipe.leaveOut.end())
            continue;
        const std::int64_t start = any && recipe.overlapsOnce ? std::max(piece.start, counted) : piece.start;
        if (piece.end <= start)
            continue;
        const double length = static_cast<double>(piece.end - start) / static_cast<double>(Hour);
        const double value = recipe.isLength ? length * recipe.unitsInHour
                                             : Reading().number(piece.value).value_or(0);
        counted = piece.end;
        any = true;
        piece.start += shift;
        sums[piece.day()] += value;
    }
    std::map<Day, std::string> days;
    for (const auto &[day, sum] : sums) {
        // A day that starts in the morning is over on the next one.
        const int later = !isNight && recipe.dayStartsAt > 0 ? 1 : 0;
        if (recipe.withToday ? !(today < day) : Day(day.number() + later) < today)
            days[day] = rounded(sum, recipe.decimals);
    }
    return days;
}

void workOut(DataSet &set, const std::vector<Piece> &pieces, std::optional<Day> until, const Recipe &own,
             const Recipe &builtIn)
{
    set.workedOut.reset();
    if (set.source != own.source)
        return;
    follow(own, set);
    if (set.column == "Sleep" && own.sleep && builtIn.sleep) {
        workOutDays(set, pieces, until, *own.sleep, *builtIn.sleep);
    } else if (set.column == "Steps" && own.steps && builtIn.steps) {
        workOutDays(set, pieces, until, *own.steps, *builtIn.steps);
    } else if (set.column == "Mood" && own.mood) {
        leaveOut(set, [&](const Record &record) {
            const bool isAboutDay = std::binary_search(set.aboutDay.begin(), set.aboutDay.end(), record.when);
            return isAboutDay ? own.mood->daily : own.mood->momentary;
        });
    } else if (set.reading.kind == Kind::Medication && own.medications && !own.medications->skipped) {
        leaveOut(set, [&](const Record &record) {
            const auto dose = readDose(record.text, set.reading);
            return !dose || !dose->skipped;
        });
    }
}

void showAs(const Recipe &recipe, const Recipe &before, Project &project)
{
    if (opensOn(recipe) != opensOn(before)) {
        if (const DataSet *first = firstOf(opensOn(recipe), recipe, project))
            project.mainSet = first->id;
    }
    const auto change = [](auto &shown, const auto &now, const auto &then) {
        if (!isSame(now, then))
            shown = now;
    };
    for (DataSet &set : project.dataSets) {
        if (set.source != recipe.source)
            continue;
        Reading &reading = set.reading;
        const auto &daily = set.column == "Sleep" ? recipe.sleep : recipe.steps;
        const auto &dailyBefore = set.column == "Sleep" ? before.sleep : before.steps;
        if (set.column == "Mood" && recipe.mood && reading.kind == Kind::Mood) {
            const MoodRecipe then = before.mood.value_or(MoodRecipe());
            change(reading.combine, recipe.mood->combine, then.combine);
            change(reading.asYesNo, recipe.mood->asYesNo, then.asYesNo);
            change(reading.yes, recipe.mood->yes, then.yes);
            change(reading.groups, recipe.mood->groups, then.groups);
        } else if ((set.column == "Sleep" || set.column == "Steps") && daily && reading.kind == Kind::Number) {
            const DailyRecipe then = dailyBefore.value_or(DailyRecipe());
            change(reading.asYesNo, daily->asYesNo, then.asYesNo);
            change(reading.yes, daily->yes, then.yes);
        } else if (reading.kind == Kind::Medication && recipe.medications) {
            const MedicationChoices then = before.medications.value_or(MedicationRecipe()).choices;
            change(reading.medication.byDose, recipe.medications->choices.byDose, then.byDose);
            change(reading.medication.unmarked, recipe.medications->choices.unmarked, then.unmarked);
        }
    }
}

std::string withChoices(std::string text, const Project &project)
{
    std::vector<RecipeMistake> mistakes;
    const auto recipe = Recipe::read(text, mistakes);
    if (!recipe)
        return text;
    // Only if the recipe would open on another one that the project has too.
    const DataSet *main = project.mainMeasure();
    const DataSet *first = firstOf(opensOn(*recipe), *recipe, project);
    if (main && first && main != first && main->source == recipe->source) {
        const auto idOf = [&](const auto &item) { return item ? item->id : std::string(); };
        const std::string id = main->column == "Mood" ? idOf(recipe->mood) : main->column == "Sleep"
            ? idOf(recipe->sleep) : main->column == "Steps" ? idOf(recipe->steps) : std::string();
        Json list = Json::list();
        list.add(id);
        for (const std::string &other : recipe->openOn) {
            if (other != id)
                list.add(other);
        }
        if (!id.empty())
            text = withSetting(text, {}, "chart.openOn", list);
    }
    for (const DataSet &set : project.dataSets) {
        if (set.source != recipe->source)
            continue;
        const Reading &reading = set.reading;
        const YesRule &yes = reading.yes;
        const auto say = [&](const std::string &item, std::string_view setting, const Json &value) {
            text = withSetting(text, item, setting, value);
        };
        if (set.column == "Mood" && reading.kind == Kind::Mood) {
            say("Mood", "workOut.severalInOneDay", combineName(reading.combine));
            say("Mood", "show.as", reading.asYesNo ? "yes or no" : "mood");
            say("Mood", "show.yes.name", yes.yes.empty() ? GoodDays : yes.yes);
            say("Mood", "show.no.name", yes.no.empty() ? RoughDays : yes.no);
            // A recipe has no way to say that every mood is a yes, or only the low ones.
            const int above = static_cast<int>(yes.from.value_or(1)) - 1;
            if (!yes.below && above >= -3)
                say("Mood", "show.yes.level", std::string(moodLevelName(above)));
            Json groups = Json::list();
            for (const MoodGroup &group : reading.groups.empty() ? suggestedGroups() : reading.groups) {
                Json one = Json::object();
                one.set("name", group.name);
                one.set("lowest", std::string(moodLevelName(group.from)));
                groups.add(std::move(one));
            }
            say("Mood", "show.groupsToStartWith", groups);
        } else if ((set.column == "Sleep" || set.column == "Steps") && reading.kind == Kind::Number) {
            say(set.column, "show.as", reading.asYesNo ? "yes or no" : "number");
            say(set.column, "show.yes.when", yes.below ? "at most" : "at least");
            say(set.column, "show.yes.value", yes.from ? Json(*yes.from) : Json(MiddleOfDays));
        }
    }
    return text;
}

}
