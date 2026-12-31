// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "health.h"

#include "medication.h"
#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <tuple>
#include <utility>

namespace basset {
namespace {
constexpr std::int64_t Minute = 60 * 1000;
constexpr std::int64_t Hour = 60 * Minute;
constexpr std::int64_t FullDay = 24 * Hour;

enum Column { Mood, Sleep, StepCount, ColumnCount };
constexpr std::array<const char *, ColumnCount> Names{"Mood", "Sleep", "Steps"};

When localTime(const HealthRecords::Moment &moment)
{
    const std::int64_t local = moment.utc + moment.offset * Minute;
    const std::int64_t day = (local >= 0 ? local : local - FullDay + 1) / FullDay;
    return {Day(static_cast<int>(day)), static_cast<int>(local - day * FullDay)};
}

using Rows = std::map<When, std::array<std::string, ColumnCount>>;

// The doses of each medication, by its name. Strengths of the same one are joined.
std::map<std::string, std::map<When, std::string>> dosesOf(std::vector<HealthRecords::Dose> doses)
{
    const auto order = [](const HealthRecords::Dose &dose) {
        return std::make_tuple(dose.when.utc, dose.medication, dose.skipped, dose.quantity);
    };
    std::sort(doses.begin(), doses.end(), [&](const auto &a, const auto &b) { return order(a) < order(b); });
    std::map<std::string, std::string> names; // the way each one is written first
    std::map<std::string, std::map<When, std::string>> found;
    for (const auto &dose : doses) {
        const NameParts parts = splitMedicationName(dose.medication);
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
std::vector<When> addMoods(Rows &rows, std::vector<HealthRecords::Mood> moods)
{
    // The same records always give the same rows, in whatever order they came.
    const auto order = [](const HealthRecords::Mood &mood) {
        return std::make_tuple(mood.when.utc, mood.wholeDay, mood.value);
    };
    std::sort(moods.begin(), moods.end(), [&](const auto &a, const auto &b) { return order(a) < order(b); });
    std::vector<When> wholeDays;
    Taken taken;
    for (const auto &mood : moods) {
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

void addSleep(Rows &rows, std::vector<HealthRecords::Asleep> sleep, Day today)
{
    std::sort(sleep.begin(), sleep.end(),
              [](const auto &a, const auto &b) { return a.start.utc < b.start.utc; });
    std::map<Day, std::int64_t> nights;
    std::int64_t counted = 0; // up to here, every minute has been counted
    bool any = false;
    for (const auto &part : sleep) {
        const std::int64_t start = any ? std::max(part.start.utc, counted) : part.start.utc;
        if (part.end.utc <= start)
            continue;
        const Day night = localTime({part.start.utc + 6 * Hour, part.start.offset}).day;
        nights[night] += part.end.utc - start;
        counted = part.end.utc;
        any = true;
    }
    for (const auto &[night, length] : nights) {
        const double hours = static_cast<double>(length) / static_cast<double>(Hour);
        if (night < today)
            rows[{night}][Sleep] = plain(std::round(hours * 100) / 100);
    }
}
}

ImportDraft readHealth(const HealthRecords &records, FileError &error)
{
    Rows rows;
    std::vector<When> aboutDay = addMoods(rows, records.moods);
    addSleep(rows, records.sleep, records.today);
    for (const auto &steps : records.steps) {
        if (steps.day < records.today)
            rows[{steps.day}][StepCount] = plain(std::round(steps.count));
    }

    const auto doses = dosesOf(records.doses);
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
    if (!error.title.empty())
        return draft;
    // What the columns are is known here, so nothing is left to a guess.
    for (std::size_t i = 0; i < columns.size(); ++i) {
        Reading reading;
        reading.name = Names[columns[i]];
        if (columns[i] == Mood) {
            // Happy or not, until the user wants more detail. The exact moods stay.
            reading.kind = Kind::Mood;
            reading.asYesNo = true;
            draft.aboutDay[i + 1] = std::move(aboutDay);
        }
        if (columns[i] == Sleep)
            reading.unit = "hours";
        if (columns[i] == StepCount)
            reading.combine = Combine::Total; // so that steps logged by hand can be added
        draft.readings[i + 1] = reading;
    }
    std::size_t place = columns.size() + 1;
    for (const auto &[name, times] : doses) {
        Reading reading;
        reading.name = name;
        reading.kind = Kind::Medication;
        draft.readings[place++] = reading;
    }
    return draft;
}

}
