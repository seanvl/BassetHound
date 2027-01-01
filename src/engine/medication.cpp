// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "medication.h"

#include "series.h"
#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <regex>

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

bool isLess(const Amounts &a, const Amounts &b)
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
    const DoseRules &rules = reading.medication.doses;
    course.usualGap = rules.gap.value_or(Series::from(marked).usualGap());
    course.late = rules.late.value_or(course.usualGap / 2);
    const bool isWeekly = course.usualGap >= 6 && course.usualGap <= 8;
    course.lasts = course.usualGap * (isWeekly && rules.weeklyLastsThroughOneMissed ? 2 : 1);
    const int longest = std::max(rules.breakDays, rules.breakGaps * course.usualGap);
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

    for (std::size_t i = 0; i < stretches.size(); ++i) {
        const DoseSpan &stretch = stretches[i];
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
                && (it->first < end || !isLess(dose.amounts, span.amounts));
            if (isWhole && dose.amounts != span.amounts) {
                span.last = Day(it->first.number() - 1);
                if (!(span.last < span.first))
                    course.spans.push_back(span);
                span = {it->first, it->first, dose.amounts};
            }
        }
        // A weekly dose counts for its week, and maybe for the next one.
        int last = stretch.last.number() + course.usualGap - 1;
        if (const auto since = course.sinceTaken(stretch.last); since && course.lastsThroughOneMissed())
            last = std::max(last, stretch.last.number() - *since + course.lasts - 1);
        if (i + 1 < stretches.size())
            last = std::min(last, stretches[i + 1].first.number() - 1);
        span.last = Day(last);
        course.spans.push_back(span);
    }
    for (const DoseSpan &span : course.spans) {
        if (std::find(course.doses.begin(), course.doses.end(), span.amounts) == course.doses.end())
            course.doses.push_back(span.amounts);
    }
    std::sort(course.doses.begin(), course.doses.end(), isLess);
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

NameParts splitMedicationName(std::string_view name, const MedicationNames &rules)
{
    const std::string text = simplified(name);
    const std::string low = lower(text); // changes only plain letters, so the places stay the same
    const NameParts whole{text, {}, {}};
    const auto numberIn = [](const std::string &digits) { return Reading().number(digits); };
    const auto has = [&low](const std::vector<std::string> &words) {
        return std::any_of(words.begin(), words.end(), [&low](const std::string &word) { return low.find(word) != std::string::npos; });
    };

    // Some lists put what is in a pen first: "0.5 ML Example 5 MG/ML Auto-Injector [Brand]".
    static const std::regex Contents(R"(^(\d[\d.,]*) ?ml )");
    std::smatch match;
    std::optional<double> contents;
    std::size_t start = 0;
    if (std::regex_search(low, match, Contents)) {
        contents = numberIn(match[1]);
        start = static_cast<std::size_t>(match.length());
    }

    static const std::regex Strength("(^| )(\\d[\\d.,]*) ?(mg|mcg|ug|\u00b5g|\u03bcg|iu|meq)(?=[ /]|$)");
    const std::string rest = low.substr(start);
    std::sregex_iterator found(rest.begin(), rest.end(), Strength);
    // Without a strength there is nothing to take off, and two are not one amount.
    if (found == std::sregex_iterator() || found->position() == 0 || std::next(found) != std::sregex_iterator())
        return whole;
    NameParts parts;
    parts.name = text.substr(start, static_cast<std::size_t>(found->position()));
    const auto strength = numberIn((*found)[2]);
    const std::string unit = unitFrom((*found)[3].str());
    if (std::find(rules.units.begin(), rules.units.end(), unit) == rules.units.end())
        return whole;
    if (contents) {
        const std::size_t open = text.rfind('[');
        if (open != std::string::npos && text.back() == ']' && open + 2 < text.size())
            parts.name = text.substr(open + 1, text.size() - open - 2);
    }

    // In a liquid the strength is for some millilitres, and one dose is that much only when they
    // are all taken at once. Nobody can tell from the name how much syrup was taken.
    static const std::regex Volume(R"(^ ?(/|in |per ) ?(\d[\d.,]*)? ?ml(?=[ /]|$))");
    const std::string after = found->suffix();
    std::optional<double> amount = strength;
    if (std::regex_search(after, match, Volume)) {
        const auto volume = match[2].matched ? numberIn(match[2]) : std::nullopt;
        if (!volume && strength && contents)
            amount = *strength * *contents;
        const double taken = volume.value_or(contents.value_or(0));
        const bool isPoured = has(rules.poured);
        const bool isOnce = has(rules.usedUpAtOnce);
        const bool isSmall = taken < 1 || (taken == 1 && has({"pen", "inject", "syringe"}));
        if (taken <= 0 || isPoured || !(isOnce || isSmall))
            amount.reset();
    } else if (after.compare(0, 1, "/") == 0 || after.compare(0, 2, " /") == 0) {
        amount.reset(); // for each puff or hour
    }
    if (amount) {
        parts.strength = amount;
        parts.unit = unit;
    }
    if (!rules.join)
        parts.name = text;
    return parts;
}

// For one that lasts through a missed dose, so a skipped one is looked past.
static bool stillLasts(const Course &course, Day day)
{
    const auto since = course.sinceTaken(day);
    if (!since || *since < course.lasts)
        return since.has_value();
    const int last = day.number() - *since;
    const auto next = std::find_if(course.days.upper_bound(day), course.days.end(),
                                   [](const auto &one) { return one.second.taken > 0; });
    return next != course.days.end() && next->first.number() - last <= course.lasts + course.late;
}

DailyValues takenDays(const Course &course, Day from, Day to)
{
    DailyValues taken;
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        if (course.lastsThroughOneMissed()) {
            taken[day] = stillLasts(course, day);
            continue;
        }
        const auto next = course.days.lower_bound(day);
        if (next != course.days.end() && next->first == day) {
            taken[day] = next->second.skipped == 0;
            continue;
        }
        if (std::binary_search(course.unmarked.begin(), course.unmarked.end(), day))
            continue;
        bool lasts = false;
        if (next != course.days.begin()) {
            const auto &[last, dose] = *std::prev(next);
            const bool isLate = next != course.days.end() && next->second.skipped == 0
                && next->first.number() - last.number() <= course.usualGap + course.late;
            lasts = dose.skipped == 0 && (day.number() - last.number() < course.usualGap || isLate);
        }
        taken[day] = lasts;
    }
    return taken;
}

DayKinds byTaken(const Course &course, Day from, Day to)
{
    DayKinds kinds;
    if (course.days.empty())
        return kinds;
    kinds.count = 2;
    for (const auto &[day, taken] : takenDays(course, from, to))
        kinds.places[day] = 1 - taken;
    return kinds;
}

DayKinds byDose(const Course &course, Day from, Day to)
{
    DayKinds kinds;
    if (course.spans.empty())
        return kinds;
    const std::size_t doses = course.doses.size();
    kinds.count = doses + 2;
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        const auto dose = course.doseOn(day);
        kinds.places[day] = static_cast<double>(dose ? *dose + 1 : day < course.spans.front().first ? 0 : doses + 1);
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
