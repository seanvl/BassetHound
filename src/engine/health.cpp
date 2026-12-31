// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "health.h"

#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace basset {
namespace {
constexpr std::int64_t Minute = 60 * 1000;
constexpr std::int64_t Hour = 60 * Minute;
constexpr std::int64_t FullDay = 24 * Hour;

enum Column { DayMood, MomentMood, Sleep, StepCount, ColumnCount };
constexpr std::array<const char *, ColumnCount> Names{"Daily mood", "Momentary mood", "Sleep", "Steps"};

When localTime(const HealthRecords::Moment &moment)
{
    const std::int64_t local = moment.utc + moment.offset * Minute;
    const std::int64_t day = (local >= 0 ? local : local - FullDay + 1) / FullDay;
    return {Day(static_cast<int>(day)), static_cast<int>(local - day * FullDay)};
}

using Rows = std::map<When, std::array<std::string, ColumnCount>>;

void addMoods(Rows &rows, std::vector<HealthRecords::Mood> moods)
{
    // The same records always give the same rows, in whatever order they came.
    std::sort(moods.begin(), moods.end(), [](const auto &a, const auto &b) {
        return std::make_pair(a.when.utc, a.value) < std::make_pair(b.when.utc, b.value);
    });
    for (const auto &mood : moods) {
        const Column column = mood.wholeDay ? DayMood : MomentMood;
        const std::string value = plain(mood.value);
        When when = localTime(mood.when);
        // Two different moods at one moment are both kept, a thousandth of a second apart.
        while (when.milliseconds < FullDay - 1) {
            const std::string &there = rows[when][column];
            if (there.empty() || there == value)
                break;
            ++when.milliseconds;
        }
        rows[when][column] = value;
    }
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
    addMoods(rows, records.moods);
    addSleep(rows, records.sleep, records.today);
    for (const auto &steps : records.steps) {
        if (steps.day < records.today)
            rows[{steps.day}][StepCount] = plain(std::round(steps.count));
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
    if (columns.empty()) {
        error = {"Apple Health gave the app no records",
                 "There may be none, or the app may not be allowed to read them. Health does not say which. "
                 "To check, open the Health app, tap your picture, then Apps, then Basset Hound, and turn on "
                 "what you want to bring in. Sleep and steps arrive the day after."};
        return {};
    }
    // The first mood is what the chart opens on, so that is the one used most.
    if (filled[MomentMood] > filled[DayMood] && filled[DayMood])
        std::swap(columns[0], columns[1]);

    std::string text = "Date";
    for (const std::size_t column : columns)
        text += std::string(",") + Names[column];
    for (const auto &[when, values] : rows) {
        text += '\n' + when.toString();
        for (const std::size_t column : columns)
            text += ',' + values[column];
    }
    ImportDraft draft = ImportDraft::read(text, error);
    if (!error.title.empty())
        return draft;
    // What the columns are is known here, so nothing is left to a guess.
    for (std::size_t i = 0; i < columns.size(); ++i) {
        Reading reading;
        reading.name = Names[columns[i]];
        if (columns[i] == DayMood || columns[i] == MomentMood) {
            // Happy or not, until the user wants more detail. The exact moods stay.
            reading.kind = Kind::YesNo;
            reading.detail = Kind::Mood;
        }
        if (columns[i] == Sleep)
            reading.unit = "hours";
        draft.readings[i + 1] = reading;
    }
    return draft;
}

}
