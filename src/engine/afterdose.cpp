// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "afterdose.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace basset {
namespace {
constexpr int Minute = 60 * 1000;
constexpr int DayMinutes = 24 * 60;
// Pills that are taken together are often logged one after the other.
constexpr int Together = 5;

// Minutes on the clock since 1970.
int minuteOf(const When &when)
{
    return when.day.number() * DayMinutes + when.milliseconds / Minute;
}

// The day of such a minute, also before 1970.
Day dayOf(int minute)
{
    return Day((minute >= 0 ? minute : minute - DayMinutes + 1) / DayMinutes);
}

// What was taken at one time.
struct Taking
{
    int first = 0; // in minutes, when it was logged
    int last = 0;
    Amounts amounts;
    bool isKnown = true; // whether all of it says how much it was
};

struct Takings
{
    std::vector<Taking> timed; // in order of time
    std::set<Day> untimed; // days with a dose that has no time
};

Takings takingsOf(const DataSet &medication)
{
    Takings takings;
    for (const Record &record : medication.shown()) {
        const auto dose = readDose(record.text, medication.reading);
        if (!dose || dose->skipped)
            continue;
        if (record.when.isWholeDay()) {
            takings.untimed.insert(record.when.day);
            continue;
        }
        const int minute = minuteOf(record.when);
        if (takings.timed.empty() || minute - takings.timed.back().first >= Together)
            takings.timed.push_back({minute, minute, {}, true});
        Taking &taking = takings.timed.back();
        taking.last = minute;
        if (dose->amount)
            taking.amounts[dose->unit] += *dose->amount;
        else
            taking.isKnown = false;
    }
    for (Taking &taking : takings.timed) {
        if (!taking.isKnown)
            taking.amounts.clear(); // it was more than the part that is known
    }
    return takings;
}

// The values after one dose.
struct After
{
    std::vector<double> values;
    std::vector<int> minutes;
};

AfterPart partOf(const std::vector<std::pair<const Taking *, const After *>> &doses)
{
    AfterPart part;
    std::vector<Amounts> amounts;
    for (const auto &[taking, after] : doses) {
        if (std::find(amounts.begin(), amounts.end(), taking->amounts) == amounts.end())
            amounts.push_back(taking->amounts);
    }
    std::sort(amounts.begin(), amounts.end(), isLess);
    part.amounts.resize(amounts.size());
    std::vector<std::vector<int>> minutes(amounts.size());
    for (const auto &[taking, after] : doses) {
        const auto place = std::find(amounts.begin(), amounts.end(), taking->amounts) - amounts.begin();
        part.pairs.push_back({dayOf(taking->first), combined(after->values, Combine::Average),
                              static_cast<double>(place)});
        AfterAmount &amount = part.amounts[place];
        amount.values += static_cast<int>(after->values.size());
        minutes[place].insert(minutes[place].end(), after->minutes.begin(), after->minutes.end());
    }
    const auto groups = byCategory(part.pairs, amounts.size());
    for (std::size_t i = 0; i < amounts.size(); ++i) {
        const auto middle = minutes[i].begin() + static_cast<std::ptrdiff_t>(minutes[i].size() / 2);
        std::nth_element(minutes[i].begin(), middle, minutes[i].end());
        AfterAmount &amount = part.amounts[i];
        amount.amounts = amounts[i];
        amount.average = groups[i].average;
        amount.doses = groups[i].days;
        amount.minutes = *middle;
    }
    return part;
}
}

int AfterDose::used() const
{
    int count = 0;
    for (const AfterPart *part : {&morning, &later}) {
        for (const AfterAmount &amount : part->amounts)
            count += amount.values;
    }
    return count;
}

AfterDose afterDose(const DataSet &measure, const Reading &reading, const DataSet &medication,
                    const AfterChoices &choices, Day from, Day to)
{
    AfterDose result;
    const Takings takings = takingsOf(medication);
    const std::set<When> aboutDay(measure.aboutDay.begin(), measure.aboutDay.end());
    const int longest = choices.hours * 60;
    std::map<const Taking *, After> found;
    bool hasTimes = false;
    for (const Record &record : measure.shown()) {
        const Day day = record.when.day;
        if (day < from || to < day)
            continue;
        const auto value = reading.value(record.text);
        if (!value)
            continue;
        if (record.when.isWholeDay() || aboutDay.count(record.when)) {
            ++result.wholeDay;
            continue;
        }
        hasTimes = true;
        const int minute = minuteOf(record.when);
        const auto next = std::upper_bound(takings.timed.begin(), takings.timed.end(), minute,
                                           [](int time, const Taking &taking) { return time < taking.first; });
        const Taking *last = next == takings.timed.begin() ? nullptr : &*std::prev(next);
        if (last && minute <= last->last) {
            ++result.sameTime;
            continue;
        }
        const bool counts = last && minute - last->last <= longest;
        // A dose without a time on one of these days may have been the last one.
        const Day since = dayOf(counts ? last->last : minute - longest);
        const auto untimed = takings.untimed.lower_bound(since);
        if (untimed != takings.untimed.end() && !(day < *untimed)) {
            ++result.noTime;
        } else if (!counts) {
            ++result.noDose;
        } else {
            After &after = found[last];
            after.values.push_back(*value);
            after.minutes.push_back(minute - last->last);
        }
    }

    std::vector<std::pair<const Taking *, const After *>> morning;
    std::vector<std::pair<const Taking *, const After *>> later;
    for (const auto &[taking, after] : found) { // in order of time, as they are in one list
        const int hour = (taking->first - dayOf(taking->first).number() * DayMinutes) / 60;
        const bool isMorning = hour >= AfterChoices::MorningFrom && hour < choices.morningUntil;
        (isMorning ? morning : later).emplace_back(taking, &after);
    }
    result.morning = partOf(morning);
    result.later = partOf(later);
    result.isPossible = hasTimes && !takings.timed.empty();
    return result;
}

}
