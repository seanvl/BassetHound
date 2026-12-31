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
constexpr const char *OldDayMood = "Daily mood";
constexpr const char *OldMomentMood = "Momentary mood";

When localTime(const HealthRecords::Moment &moment)
{
    const std::int64_t local = moment.utc + moment.offset * Minute;
    const std::int64_t day = (local >= 0 ? local : local - FullDay + 1) / FullDay;
    return {Day(static_cast<int>(day)), static_cast<int>(local - day * FullDay)};
}

using Rows = std::map<When, std::array<std::string, ColumnCount>>;

// Two different entries at one moment are both kept, a thousandth of a second apart.
// Returns when the entry is, or nothing if the same one is there already.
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
            reading.kind = Kind::YesNo;
            reading.detail = Kind::Mood;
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

bool joinHealthMoods(Project &project)
{
    std::vector<std::size_t> days;
    std::vector<std::size_t> moments;
    for (std::size_t i = 0; i < project.dataSets.size(); ++i) {
        const DataSet &set = project.dataSets[i];
        if (set.source != "Apple Health" || !set.reading.isAboutMood())
            continue;
        if (set.column == Names[Mood])
            return false;
        if (set.column == OldDayMood)
            days.push_back(i);
        if (set.column == OldMomentMood)
            moments.push_back(i);
    }
    if (days.size() > 1 || moments.size() > 1 || (days.empty() && moments.empty()))
        return false;

    std::vector<Record> records;
    std::vector<Record> replaced;
    std::vector<When> aboutDay;
    Taken taken;
    if (!moments.empty()) {
        const DataSet &set = project.dataSets[moments[0]];
        records = set.records;
        replaced = set.replaced;
        for (const Record &record : records)
            taken[record.when] = {record.text, false};
    }
    if (!days.empty()) {
        const DataSet &set = project.dataSets[days[0]];
        replaced.insert(replaced.end(), set.replaced.begin(), set.replaced.end());
        for (const Record &record : set.records) {
            // One that was logged by hand may have no time, and stays as it is.
            const When when = place(taken, record.when, record.text, true).value_or(record.when);
            records.push_back({when, record.text});
            aboutDay.push_back(when);
        }
    }
    std::stable_sort(records.begin(), records.end(),
                     [](const Record &a, const Record &b) { return a.when < b.when; });

    // The one that the user looks at stays, with what they chose for it.
    std::size_t keep = moments.empty() ? days[0] : moments[0];
    if (!days.empty() && !moments.empty()) {
        const DataSet &day = project.dataSets[days[0]];
        const DataSet &moment = project.dataSets[moments[0]];
        if (day.reading.low != moment.reading.low || day.reading.high != moment.reading.high
            || day.reading.decimalComma != moment.reading.decimalComma)
            return false; // the same number would mean something else
        if (project.mainSet == day.id || (project.mainSet != moment.id && project.shows(day.id)))
            keep = days[0];
    }
    DataSet &kept = project.dataSets[keep];
    if (!days.empty() && !moments.empty()) {
        const std::size_t other = keep == days[0] ? moments[0] : days[0];
        const DataSet &gone = project.dataSets[other];
        if (kept.reading.yes.isEmpty())
            kept.reading.yes = gone.reading.yes;
        kept.others.addMissing(gone.others);
        auto &layers = project.layers;
        std::replace(layers.begin(), layers.end(), ChartItem(gone.id), ChartItem(kept.id));
        const auto first = std::find(layers.begin(), layers.end(), ChartItem(kept.id));
        if (first != layers.end())
            layers.erase(std::remove(first + 1, layers.end(), ChartItem(kept.id)), layers.end());
        if (project.mainSet == kept.id)
            layers.erase(std::remove(layers.begin(), layers.end(), ChartItem(kept.id)), layers.end());
    }
    if (kept.reading.name == OldDayMood || kept.reading.name == OldMomentMood)
        kept.reading.name = Names[Mood];
    kept.column = Names[Mood];
    kept.records = std::move(records);
    kept.replaced = std::move(replaced);
    kept.aboutDay = std::move(aboutDay);
    if (!days.empty() && !moments.empty())
        project.dataSets.erase(project.dataSets.begin()
                               + static_cast<std::ptrdiff_t>(keep == days[0] ? moments[0] : days[0]));
    return true;
}

}
