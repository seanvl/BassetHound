// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "health.h"

#include "days.h"
#include "medication.h"
#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

namespace basset {
namespace {
constexpr std::int64_t Minute = 60 * 1000;
constexpr std::int64_t Hour = 60 * Minute;
constexpr std::int64_t FullDay = 24 * Hour;

enum Column { Mood, Sleep, StepCount, ColumnCount };
// What the columns are called in what is saved, so that a later look at the source finds them.
// What the user sees comes from the recipe.
constexpr std::array<const char *, ColumnCount> Names{"Mood", "Sleep", "Steps"};

When localTime(const HealthRecords::Moment &moment)
{
    const std::int64_t local = moment.utc + moment.offset * Minute;
    const std::int64_t day = (local >= 0 ? local : local - FullDay + 1) / FullDay;
    return {Day(static_cast<int>(day)), static_cast<int>(local - day * FullDay)};
}

using Rows = std::map<When, std::array<std::string, ColumnCount>>;

// The doses of each medication, by its name.
std::map<std::string, std::map<When, std::string>> dosesOf(std::vector<HealthRecords::Dose> doses,
                                                           const MedicationRecipe &recipe)
{
    const auto order = [](const HealthRecords::Dose &dose) {
        return std::make_tuple(dose.when.utc, dose.medication, dose.skipped, dose.quantity);
    };
    std::sort(doses.begin(), doses.end(), [&](const auto &a, const auto &b) { return order(a) < order(b); });
    std::map<std::string, std::string> names; // the way each one is written first
    std::map<std::string, std::map<When, std::string>> found;
    for (const auto &dose : doses) {
        if (dose.skipped ? !recipe.skipped : !recipe.taken)
            continue;
        const NameParts parts = splitMedicationName(dose.medication, recipe.names);
        if (parts.name.empty())
            continue;
        std::string text = "skipped";
        if (!dose.skipped && parts.strength)
            text = plain(dose.quantity * *parts.strength) + ' ' + parts.unit;
        else if (!dose.skipped)
            text = dose.quantity == 1 ? "taken" : plain(dose.quantity) + " doses";
        auto &times = found[names.emplace(lower(parts.name), parts.name).first->second];
        // Two at the same moment are two doses.
        When when = localTime(dose.when);
        while (times.count(when) && when.milliseconds < FullDay - 1)
            ++when.milliseconds;
        times[when] = text;
    }
    return found;
}

// When each medication was due, by its name in small letters. Strengths that were joined have a
// plan together.
std::map<std::string, DosePlan> plansOf(const HealthRecords &records, const MedicationRecipe &recipe)
{
    // Somebody who goes on to another strength may leave the reminders of the old one on, so the
    // plan of a strength ends with its last marked dose, unless that is the last one of all.
    struct Strength
    {
        std::set<Day> due;
        std::optional<Day> first;
        std::optional<Day> last;
    };
    std::map<std::string, std::map<std::string, Strength>> strengths;
    std::map<std::string, DosePlan> plans;
    const auto keyOf = [&](const std::string &medication) {
        return lower(splitMedicationName(medication, recipe.names).name);
    };
    for (const auto &dose : records.doses) {
        const std::string key = keyOf(dose.medication);
        Strength &strength = strengths[key][dose.medication];
        const Day day = localTime(dose.when).day;
        strength.first = std::min(strength.first.value_or(day), day);
        strength.last = std::max(strength.last.value_or(day), day);
        if (dose.due)
            strength.due.insert(localTime(*dose.due).day);
        plans[key].asNeeded = plans[key].asNeeded || dose.asNeeded;
    }
    for (const auto &planned : records.planned) {
        const Day day = localTime(planned.due).day;
        if (day < records.today) // today's can still be marked
            strengths[keyOf(planned.medication)][planned.medication].due.insert(day);
    }
    for (auto &[key, all] : strengths) {
        std::optional<Day> last;
        for (const auto &[name, strength] : all) {
            if (strength.last)
                last = std::max(last.value_or(*strength.last), *strength.last);
        }
        std::set<Day> due;
        for (const auto &[name, strength] : all) {
            if (!strength.last)
                continue;
            for (const Day day : strength.due) {
                // The planned day of the first dose can be a little before it, or after the last.
                const bool isBefore = all.size() > 1 && day.number() < strength.first->number() - 3;
                if (!isBefore && (!(*strength.last < day) || *strength.last == *last))
                    due.insert(day);
            }
        }
        plans[key].due.assign(due.begin(), due.end());
    }
    for (auto &[key, plan] : plans) {
        if (!records.plansKnown)
            plan = {};
    }
    std::map<std::string, bool> archived; // only if all of its strengths are
    for (const auto &medication : records.medications) {
        const auto it = archived.emplace(keyOf(medication.name), true).first;
        it->second = it->second && medication.archived;
    }
    for (const auto &[key, isArchived] : archived)
        plans[key].archived = isArchived;
    return plans;
}

// A cell of a CSV file, whatever is in it.
std::string quoted(const std::string &text)
{
    std::string cell = "\"";
    for (const char c : text)
        cell += c == '"' ? std::string("\"\"") : std::string(1, c);
    return cell + '"';
}

using Taken = std::map<When, std::pair<std::string, bool>>;
// Two different entries at one moment are both kept, a thousandth of a second apart.
// Returns when the entry is, or nothing if the same one is there already.
std::optional<When> place(Taken &taken, When when, const std::string &value, bool wholeDay)
{
    const std::pair<std::string, bool> entry{value, wholeDay};
    for (auto it = taken.find(when); it != taken.end(); it = taken.find(when)) {
        if (it->second == entry || when.isWholeDay() || when.milliseconds >= FullDay - 1)
            return std::nullopt;
        ++when.milliseconds;
    }
    taken[when] = entry;
    return when;
}

// Returns when the moods about whole days are.
std::vector<When> addMoods(Rows &rows, std::vector<HealthRecords::Mood> moods, const MoodRecipe &recipe)
{
    // The same records always give the same rows, in whatever order they came.
    const auto order = [](const HealthRecords::Mood &mood) {
        return std::make_tuple(mood.when.utc, mood.wholeDay, mood.value);
    };
    std::sort(moods.begin(), moods.end(), [&](const auto &a, const auto &b) { return order(a) < order(b); });
    std::vector<When> wholeDays;
    Taken taken;
    for (const auto &mood : moods) {
        if (mood.wholeDay ? !recipe.daily : !recipe.momentary)
            continue;
        const std::string value = plain(mood.value);
        const auto when = place(taken, localTime(mood.when), value, mood.wholeDay);
        if (!when)
            continue;
        rows[*when][Mood] = value;
        if (mood.wholeDay)
            wholeDays.push_back(*when);
    }
    return wholeDays;
}

Piece pieceOf(const HealthRecords::Asleep &part)
{
    return {part.start.utc, part.end.utc, part.start.offset, part.stage};
}

Piece pieceOf(const HealthRecords::StepHour &hour)
{
    // Rounded, so that another last digit in the next look is no change.
    return {hour.start.utc, hour.start.utc + Hour, hour.start.offset, rounded(hour.count, 2)};
}

template<typename Part>
void addDays(Rows &rows, Column column, const std::vector<Part> &parts, Day today, const DailyRecipe &recipe)
{
    std::vector<Piece> pieces;
    for (const Part &part : parts)
        pieces.push_back(pieceOf(part));
    for (const auto &[day, text] : daysOf(std::move(pieces), recipe, today))
        rows[{day}][column] = text;
}
}

ImportDraft readHealth(const HealthRecords &records, const Recipe &recipe, FileError &error)
{
    Rows rows;
    std::vector<When> aboutDay;
    if (recipe.mood)
        aboutDay = addMoods(rows, records.moods, *recipe.mood);
    if (recipe.sleep)
        addDays(rows, Sleep, records.sleep, records.today, *recipe.sleep);
    if (recipe.steps && recipe.steps->dayStartsAt > 0) {
        addDays(rows, StepCount, records.stepHours, records.today, *recipe.steps);
    } else if (recipe.steps) {
        for (const auto &steps : records.steps) {
            if (steps.day < records.today || (recipe.steps->withToday && steps.day == records.today))
                rows[{steps.day}][StepCount] = rounded(steps.count, recipe.steps->decimals);
        }
    }

    std::map<std::string, std::map<When, std::string>> doses;
    if (recipe.medications)
        doses = dosesOf(records.doses, *recipe.medications);
    for (const auto &[name, times] : doses) {
        for (const auto &[when, text] : times)
            rows[when]; // so that there is a row for it
    }

    std::array<int, ColumnCount> filled{};
    for (const auto &[when, values] : rows) {
        for (std::size_t i = 0; i < values.size(); ++i)
            filled[i] += !values[i].empty();
    }
    std::vector<std::size_t> columns;
    for (std::size_t i = 0; i < filled.size(); ++i) {
        if (filled[i])
            columns.push_back(i);
    }
    if (columns.empty() && doses.empty()) {
        error = {"Apple Health gave the app no records",
                 "There may be none, or the app may not be allowed to read them. Health does not say which. "
                 "To check, open the Health app, tap your picture, then Apps, then Basset Hound, and turn on "
                 "what you want to bring in. Sleep and steps arrive the day after."};
        return {};
    }

    std::string text = "Date";
    for (const std::size_t column : columns)
        text += std::string(",") + Names[column];
    for (const auto &[name, times] : doses)
        text += ',' + quoted(name);
    for (const auto &[when, values] : rows) {
        text += '\n' + when.toString();
        for (const std::size_t column : columns)
            text += ',' + values[column];
        for (const auto &[name, times] : doses) {
            const auto dose = times.find(when);
            text += ',' + (dose == times.end() ? std::string() : dose->second);
        }
    }
    ImportDraft draft = ImportDraft::read(text, error);
    draft.plansKnown = records.plansKnown;
    if (!error.title.empty())
        return draft;
    // What the columns are is known here, so nothing is left to a guess.
    for (std::size_t i = 0; i < columns.size(); ++i) {
        Reading reading;
        if (columns[i] == Mood) {
            reading.name = recipe.mood->name;
            // Happy or not, until the user wants more detail. The exact moods stay.
            reading.kind = Kind::Mood;
            reading.combine = recipe.mood->combine;
            reading.asYesNo = recipe.mood->asYesNo;
            reading.yes = recipe.mood->yes;
            reading.groups = recipe.mood->groups;
            draft.aboutDay[i + 1] = std::move(aboutDay);
        } else {
            const DailyRecipe &daily = columns[i] == Sleep ? *recipe.sleep : *recipe.steps;
            reading.name = daily.name;
            reading.unit = daily.unit;
            reading.asYesNo = daily.asYesNo;
            reading.yes = daily.yes;
            if (columns[i] == StepCount)
                reading.combine = Combine::Total; // so that steps logged by hand can be added
        }
        draft.readings[i + 1] = reading;
    }
    std::size_t place = columns.size() + 1;
    const auto plans = recipe.medications ? plansOf(records, *recipe.medications) : std::map<std::string, DosePlan>();
    for (const auto &[name, times] : doses) {
        Reading reading;
        reading.name = name;
        reading.kind = Kind::Medication;
        reading.medication = recipe.medications->choices;
        const auto plan = plans.find(lower(name));
        if (plan != plans.end()) {
            reading.medication.plan = plan->second;
            draft.plans[place] = plan->second;
        }
        draft.readings[place++] = reading;
    }
    return draft;
}

std::map<std::string, std::vector<Piece>> piecesOf(const HealthRecords &records)
{
    std::map<std::string, std::vector<Piece>> pieces;
    const auto add = [&](Column column, Piece piece) {
        if (piece.end > piece.start && piece.day() < records.today)
            pieces[Names[column]].push_back(std::move(piece));
    };
    for (const auto &part : records.sleep)
        add(Sleep, pieceOf(part));
    for (const auto &hour : records.stepHours) {
        if (hour.count > 0)
            add(StepCount, pieceOf(hour));
    }
    return pieces;
}

}
