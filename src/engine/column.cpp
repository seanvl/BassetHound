// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "column.h"

#include "text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <locale>
#include <set>
#include <sstream>

namespace basset {
namespace {
constexpr std::size_t MostCategories = 20;

constexpr std::array<std::string_view, 7> LevelNames{
    "Very Unpleasant", "Unpleasant", "Slightly Unpleasant", "Neutral",
    "Slightly Pleasant", "Pleasant", "Very Pleasant"};

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

// Whether the marks split the whole part into groups of three, as in 1,234,567.
bool isGrouped(std::string_view text, char mark, char point)
{
    if (!text.empty() && (text[0] == '-' || text[0] == '+'))
        text.remove_prefix(1);
    const auto whole = text.substr(0, text.find(point));
    std::size_t digits = 0; // since the last mark
    bool marked = false;
    for (const char c : whole) {
        if (c == mark) {
            if (digits == 0 || digits > 3 || (marked && digits != 3))
                return false;
            marked = true;
            digits = 0;
        } else if (isDigit(c)) {
            ++digits;
        } else {
            return false;
        }
    }
    return marked && digits == 3;
}

// Digits with an optional sign, decimal point and exponent, and nothing else.
bool isPlainNumber(std::string_view text)
{
    std::size_t i = 0;
    const auto digits = [&] {
        const std::size_t start = i;
        while (i < text.size() && isDigit(text[i]))
            ++i;
        return i > start;
    };
    const auto sign = [&] { i += i < text.size() && (text[i] == '-' || text[i] == '+'); };
    sign();
    bool any = digits();
    if (i < text.size() && text[i] == '.') {
        ++i;
        any = digits() || any;
    }
    if (any && i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        sign();
        any = digits();
    }
    return any && i == text.size();
}

void guessMoodScale(Reading &reading, const ColumnFacts &facts)
{
    struct Scale { double low, high; };
    // The usual scales, smallest first. The first one that holds every value wins.
    static constexpr std::array<Scale, 9> scales{{{-1, 1}, {1, 5}, {1, 7}, {1, 10}, {0, 10},
                                                  {-3, 3}, {-5, 5}, {0, 100}, {-100, 100}}};
    reading.low = facts.lowest;
    reading.high = facts.highest;
    for (const auto &[low, high] : scales) {
        // Whole numbers above zero are never a scale from -1 to 1.
        if (high == 1 && facts.wholeNumbers && facts.lowest >= 0 && facts.numbers)
            continue;
        if (!facts.numbers || (facts.lowest >= low && facts.highest <= high)) {
            reading.low = low;
            reading.high = high;
            return;
        }
    }
}

double combined(const std::vector<double> &values, Combine how)
{
    switch (how) {
    case Combine::First:
        return values.front();
    case Combine::Last:
        return values.back();
    case Combine::Highest:
        return *std::max_element(values.begin(), values.end());
    case Combine::Lowest:
        return *std::min_element(values.begin(), values.end());
    case Combine::Average:
    case Combine::Total:
        break;
    }
    double sum = 0;
    for (const double value : values)
        sum += value;
    return how == Combine::Total ? sum : sum / static_cast<double>(values.size());
}
}

std::optional<double> Reading::number(std::string_view text) const
{
    std::string digits(trimmed(text));
    if (startsWith(digits, "\u2212")) // a typographic minus sign
        digits.replace(0, 3, "-");
    const char mark = decimalComma ? '.' : ',';
    const char point = decimalComma ? ',' : '.';
    const bool usesPoint = !decimalComma || digits.find(',') != std::string::npos;
    if (usesPoint && isGrouped(digits, mark, point))
        digits.erase(std::remove(digits.begin(), digits.end(), mark), digits.end());
    if (decimalComma && usesPoint)
        std::replace(digits.begin(), digits.end(), ',', '.');
    if (!isPlainNumber(digits))
        return std::nullopt;
    // A stream with the plain locale reads a point as a point on every computer.
    std::istringstream stream(digits);
    stream.imbue(std::locale::classic());
    double value = 0;
    stream >> value;
    if (stream.fail() || !std::isfinite(value))
        return std::nullopt;
    return value;
}

std::optional<double> Reading::mood(std::string_view text) const
{
    if (const auto level = moodLevelFromName(text))
        return *level / 3.0;
    const auto value = number(text);
    if (!value || low >= high || *value < low || *value > high)
        return std::nullopt;
    return 2 * (*value - low) / (high - low) - 1;
}

std::optional<double> Reading::value(std::string_view text) const
{
    if (kind == Kind::Mood)
        return mood(text);
    if (kind == Kind::Number)
        return number(text);
    if (const auto answer = kind == Kind::YesNo ? readYesNo(text) : std::nullopt)
        return *answer ? 1.0 : 0.0;
    return std::nullopt;
}

std::optional<bool> readYesNo(std::string_view text)
{
    const std::string word = lower(trimmed(text));
    if (word == "yes" || word == "y" || word == "true" || word == "1")
        return true;
    if (word == "no" || word == "n" || word == "false" || word == "0")
        return false;
    return std::nullopt;
}

std::optional<int> moodLevelFromName(std::string_view name)
{
    const std::string wanted = lower(simplified(name));
    for (std::size_t i = 0; i < LevelNames.size(); ++i) {
        if (wanted == lower(LevelNames[i]))
            return static_cast<int>(i) - 3;
    }
    return std::nullopt;
}

int moodLevel(double mood)
{
    return std::clamp(static_cast<int>(std::lround(mood * 3.5)), -3, 3);
}

std::string_view moodLevelName(int level)
{
    return LevelNames[static_cast<std::size_t>(std::clamp(level, -3, 3) + 3)];
}

bool ColumnFacts::fits(Kind kind) const
{
    if (kind == Kind::Mood)
        return (numbers + levels) * 2 > filled;
    if (kind == Kind::Number)
        return numbers * 2 > filled;
    if (kind == Kind::YesNo)
        return yesNos * 2 > filled;
    return true;
}

ColumnFacts lookAt(const std::vector<std::string_view> &values, const Reading &reading)
{
    ColumnFacts facts;
    std::set<std::string_view> seen;
    for (const std::string_view value : values) {
        if (value.empty())
            continue;
        ++facts.filled;
        if (const auto number = reading.number(value)) {
            facts.lowest = facts.numbers ? std::min(facts.lowest, *number) : *number;
            facts.highest = facts.numbers ? std::max(facts.highest, *number) : *number;
            facts.wholeNumbers = facts.wholeNumbers && std::floor(*number) == *number;
            ++facts.numbers;
        } else {
            facts.levels += moodLevelFromName(value).has_value();
        }
        facts.yesNos += readYesNo(value).has_value();
        if (seen.size() <= MostCategories && seen.insert(value).second && facts.samples.size() < 4)
            facts.samples.emplace_back(value);
    }
    facts.distinct = static_cast<int>(seen.size());
    return facts;
}

void takeUnitFromName(Reading &reading)
{
    const auto open = reading.name.rfind('(');
    if (open == std::string::npos || reading.name.back() != ')')
        return;
    const std::string name(trimmed(reading.name.substr(0, open)));
    const std::string unit = reading.name.substr(open + 1, reading.name.size() - open - 2);
    if (name.empty() || unit.empty() || unit.size() > 12 || unit.find(')') != std::string::npos)
        return;
    reading.name = name;
    reading.unit = unit;
}

void guess(Reading &reading, const ColumnFacts &facts)
{
    const std::string name = lower(reading.name);
    guessMoodScale(reading, facts);
    if (facts.filled == 0)
        reading.kind = Kind::LeaveOut;
    else if (containsAny(name, {"note", "comment", "remark"}))
        reading.kind = Kind::Note;
    else if (facts.levels * 2 > facts.filled
             || (containsAny(name, {"mood", "feeling", "valence"}) && facts.fits(Kind::Mood)))
        reading.kind = Kind::Mood;
    else if (facts.fits(Kind::YesNo) && facts.distinct <= 6)
        reading.kind = Kind::YesNo;
    else if (facts.fits(Kind::Number))
        reading.kind = Kind::Number;
    else if (facts.distinct <= static_cast<int>(MostCategories) && facts.filled >= 2 * facts.distinct)
        reading.kind = Kind::Category;
    else
        reading.kind = Kind::Note;

    // Prices keep their meaning when several fall on one day, and counts add up.
    if (name == "open")
        reading.combine = Combine::First;
    else if (name == "high")
        reading.combine = Combine::Highest;
    else if (name == "low")
        reading.combine = Combine::Lowest;
    else if (name == "close")
        reading.combine = Combine::Last;
    else if (containsAny(name, {"steps"}))
        reading.combine = Combine::Total;
}

DailyValues daily(const std::vector<Record> &records, const Reading &reading)
{
    std::map<Day, std::vector<double>> days;
    for (const Record &record : records) {
        if (const auto value = reading.value(record.text))
            days[record.when.day].push_back(*value);
    }
    DailyValues result;
    for (const auto &[day, values] : days)
        result[day] = combined(values, reading.combine);
    return result;
}

}
