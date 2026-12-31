// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "medication.h"

#include "series.h"
#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace basset {
namespace {
bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

// How a unit is written here, or nothing if it is not one for doses.
std::string unitFrom(std::string_view text)
{
    static const std::map<std::string, std::string, std::less<>> units{
        {"mg", "mg"}, {"mcg", "mcg"}, {"ug", "mcg"}, {"\u00b5g", "mcg"}, {"\u03bcg", "mcg"}, {"g", "g"},
        {"ml", "ml"}, {"iu", "IU"}, {"unit", "units"}, {"units", "units"}, {"%", "%"}, {"meq", "mEq"},
        {"tablet", "tablets"}, {"tablets", "tablets"}, {"pill", "pills"}, {"pills", "pills"},
        {"capsule", "capsules"}, {"capsules", "capsules"}, {"dose", "doses"}, {"doses", "doses"},
        {"puff", "puffs"}, {"puffs", "puffs"}, {"drop", "drops"}, {"drops", "drops"},
        {"patch", "patches"}, {"patches", "patches"}};
    const auto it = units.find(lower(text));
    return it == units.end() ? std::string() : it->second;
}

bool isStrength(const std::string &unit)
{
    return unit == "mg" || unit == "mcg" || unit == "IU" || unit == "mEq";
}

// Splits "20 mg" or "20mg". The number is empty if there is none at the start.
std::pair<std::string_view, std::string_view> numberAndRest(std::string_view text)
{
    std::size_t end = 0;
    while (end < text.size() && (isDigit(text[end]) || text[end] == '.' || text[end] == ','))
        ++end;
    if (end == 0 || !isDigit(text[0]))
        return {{}, text};
    return {text.substr(0, end), trimmed(text.substr(end))};
}

std::optional<bool> skippedFrom(std::string_view text)
{
    const std::string word = lower(simplified(text));
    if (word == "taken" || word == "took" || word == "took it")
        return false;
    if (word == "skipped" || word == "skip" || word == "missed" || word == "not taken")
        return true;
    return std::nullopt;
}
}

std::optional<Dose> readDose(std::string_view text, const Reading &reading)
{
    text = trimmed(text);
    if (const auto skipped = skippedFrom(text))
        return Dose{*skipped, {}, {}};
    if (const auto yes = readYesNoWord(text))
        return Dose{!*yes, {}, {}};
    const auto [digits, rest] = numberAndRest(text);
    const auto amount = digits.empty() ? std::nullopt : reading.number(digits);
    if (!amount)
        return std::nullopt;
    const std::string unit = rest.empty() ? unitFrom(reading.unit).empty() ? reading.unit : unitFrom(reading.unit)
                                          : unitFrom(rest);
    if (unit.empty() && !rest.empty())
        return std::nullopt;
    if (*amount == 0)
        return Dose{true, {}, {}};
    return Dose{false, amount, unit};
}

bool isClearlyDose(std::string_view text)
{
    if (skippedFrom(text))
        return true;
    const auto [digits, rest] = numberAndRest(trimmed(text));
    return !digits.empty() && isStrength(unitFrom(rest));
}

std::string inWords(const Amounts &amounts)
{
    std::string text;
    for (const auto &[unit, amount] : amounts) {
        if (!text.empty())
            text += " + ";
        text += plain(amount) + (unit.empty() ? "" : " " + unit);
    }
    return text;
}

static bool less(const Amounts &a, const Amounts &b)
{
    if (a.size() == 1 && b.size() == 1 && a.begin()->first == b.begin()->first)
        return a.begin()->second < b.begin()->second;
    return a < b;
}

Course courseOf(const std::vector<Record> &records, const Reading &reading)
{
    Course course;
    DailyValues marked;
    for (const Record &record : records) {
        const auto dose = readDose(record.text, reading);
        if (!dose)
            continue;
        DoseDay &day = course.days[record.when.day];
        marked[record.when.day] = 1;
        if (dose->skipped) {
            ++day.skipped;
            continue;
        }
        ++day.taken;
        if (dose->amount)
            day.amounts[dose->unit] += *dose->amount;
    }
    if (course.days.empty())
        return course;
    course.usualGap = Series::from(marked).usualGap();

    // A longer time without any record is a break, and not many missed doses.
    const int longest = std::max(7, 3 * course.usualGap);
    const Day end = course.days.rbegin()->first;
    std::vector<DoseSpan> stretches;
    for (const auto &[day, dose] : course.days) {
        if (!stretches.empty() && day.number() - stretches.back().last.number() <= longest)
            stretches.back().last = day;
        else
            stretches.push_back({day, day, {}});
    }
    if (course.isDaily()) {
        for (const DoseSpan &stretch : stretches) {
            for (int number = stretch.first.number(); number < stretch.last.number(); ++number) {
                const Day day(number);
                if (course.days.count(day))
                    continue;
                if (reading.medication.unmarked == Unmarked::Unknown)
                    course.unmarked.push_back(day);
                else if (reading.medication.unmarked == Unmarked::Taken)
                    course.days[day].taken = 1;
                else
                    course.days[day].skipped = 1;
            }
        }
    }

    for (const DoseSpan &stretch : stretches) {
        // What was taken on a day with a skipped dose is less than usual, and so may be the
        // last day, which may not be over. That is no new dose.
        Amounts now;
        for (auto it = course.days.find(stretch.first); it != course.days.end() && !(stretch.last < it->first); ++it) {
            if (it->second.skipped == 0 && !it->second.amounts.empty()) {
                now = it->second.amounts;
                break;
            }
        }
        DoseSpan span{stretch.first, stretch.first, now};
        for (auto it = course.days.find(stretch.first); it != course.days.end() && !(stretch.last < it->first); ++it) {
            const DoseDay &dose = it->second;
            const bool isWhole = dose.skipped == 0 && !dose.amounts.empty()
                && (it->first < end || !less(dose.amounts, span.amounts));
            if (isWhole && dose.amounts != span.amounts) {
                span.last = Day(it->first.number() - 1);
                if (!(span.last < span.first))
                    course.spans.push_back(span);
                span = {it->first, it->first, dose.amounts};
            }
        }
        // A weekly dose counts for its week.
        span.last = Day(stretch.last.number() + course.usualGap - 1);
        course.spans.push_back(span);
    }
    for (const DoseSpan &span : course.spans) {
        if (std::find(course.doses.begin(), course.doses.end(), span.amounts) == course.doses.end())
            course.doses.push_back(span.amounts);
    }
    std::sort(course.doses.begin(), course.doses.end(), less);
    return course;
}

std::optional<std::size_t> Course::doseOn(Day day) const
{
    for (const DoseSpan &span : spans) {
        if (!(day < span.first) && !(span.last < day))
            return static_cast<std::size_t>(std::find(doses.begin(), doses.end(), span.amounts) - doses.begin());
    }
    return std::nullopt;
}

static std::optional<int> daysSince(const std::map<Day, DoseDay> &days, Day day, int DoseDay::*what)
{
    for (auto it = days.upper_bound(day); it != days.begin();) {
        --it;
        if (it->second.*what > 0)
            return day.number() - it->first.number();
    }
    return std::nullopt;
}

std::optional<int> Course::sinceTaken(Day day) const
{
    return daysSince(days, day, &DoseDay::taken);
}

std::optional<int> Course::sinceSkipped(Day day) const
{
    return daysSince(days, day, &DoseDay::skipped);
}

NameParts splitMedicationName(std::string_view name)
{
    const std::string text = simplified(name);
    NameParts parts{text, {}, {}};
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = std::min(text.find(' ', start), text.size());
        const auto [digits, rest] = numberAndRest(std::string_view(text).substr(start, end - start));
        if (!digits.empty()) {
            // The unit is right behind the number, or the next word.
            std::size_t next = end;
            std::string_view unit = rest;
            if (unit.empty() && end < text.size()) {
                next = std::min(text.find(' ', end + 1), text.size());
                unit = std::string_view(text).substr(end + 1, next - end - 1);
            }
            const bool isPlainUnit = isStrength(unitFrom(unit));
            // Two strengths, or one for each millilitre, are not one amount.
            if (unit.find('/') != std::string_view::npos || rest.find('/') != std::string_view::npos || parts.strength)
                return {text, {}, {}};
            if (isPlainUnit && start > 0) {
                parts.strength = Reading().number(digits);
                parts.unit = unitFrom(unit);
                parts.name = text.substr(0, start - 1);
                if (next < text.size() && (text[next] == '/' || text.compare(next, 3, " / ") == 0))
                    return {text, {}, {}};
                start = next + 1;
                continue;
            }
        }
        start = end + 1;
    }
    return parts;
}

DayKinds byDose(const Course &course, bool together, Day from, Day to)
{
    DayKinds kinds;
    if (course.spans.empty())
        return kinds;
    const std::size_t doses = together ? 1 : course.doses.size();
    kinds.count = doses + 2;
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        const auto dose = course.doseOn(day);
        kinds.places[day] = dose ? static_cast<double>(together ? 1 : *dose + 1)
            : day < course.spans.front().first ? 0 : static_cast<double>(doses + 1);
    }
    return kinds;
}

DayKinds bySkip(const Course &course, Day from, Day to)
{
    DayKinds kinds{{}, 5};
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        if (course.doseOn(day))
            kinds.places[day] = std::min(course.sinceSkipped(day).value_or(4), 4);
    }
    return kinds;
}

DayKinds byDaysSince(const Course &course, Day from, Day to)
{
    DayKinds kinds{{}, 8};
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        const auto since = course.sinceTaken(day);
        if (since && course.doseOn(day))
            kinds.places[day] = std::min(*since, 7);
    }
    return kinds;
}

}
