// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "column.h"

#include "medication.h"
#include "text.h"
#include "yesno.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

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

Reading Reading::asMood() const
{
    Reading mood = *this;
    mood.kind = Kind::Mood;
    return mood;
}

Reading Reading::asAnswers() const
{
    Reading answers = *this;
    if (canBeCharted()) {
        answers.kind = Kind::YesNo;
        answers.detail = kind;
    }
    return answers;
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
    const auto number = readPlainNumber(digits);
    if (number || kind != Kind::Number || entry != Entry::Count)
        return number;
    Reading plain = *this;
    plain.entry = Entry::Plain;
    const auto dose = readDose(text, plain);
    return dose ? std::optional(dose->skipped ? 0.0 : 1.0) : std::nullopt;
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
    if (kind != Kind::YesNo)
        return std::nullopt;
    if (!detail) {
        const auto answer = readYesNo(text);
        return answer ? std::optional(*answer ? 1.0 : 0.0) : std::nullopt;
    }
    if (const auto answer = readYesNoWord(text))
        return *answer ? 1.0 : 0.0;
    // Logged on a scale before or after this was a yes or no.
    Reading scale = *this;
    scale.kind = *detail;
    const auto number = scale.value(text);
    if (!number)
        return std::nullopt;
    const YesRule rule = settled(scale, {});
    return rule.allows(scale.kind == Kind::Mood ? moodAnswerLevel(*number) : *number) ? 1.0 : 0.0;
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

std::optional<bool> readYesNoWord(std::string_view text)
{
    const std::string_view word = trimmed(text);
    return word == "1" || word == "0" ? std::nullopt : readYesNo(word);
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

int moodAnswerLevel(double mood)
{
    constexpr double Tiny = 1e-9; // what adding up leaves of an average of 0
    return mood > Tiny ? std::max(moodLevel(mood), 1) : moodLevel(mood);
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
    if (kind == Kind::Medication)
        return doses * 2 > filled && (clearDoses > 0 || yesNos * 2 > filled);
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
            facts.doses += *number >= 0;
        } else {
            facts.levels += moodLevelFromName(value).has_value();
            facts.doses += readDose(value, reading).has_value();
            facts.clearDoses += isClearlyDose(value);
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
    else if (facts.clearDoses > 0 && facts.doses == facts.filled)
        reading.kind = Kind::Medication;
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
    else if (reading.kind == Kind::Number && addsUp(reading).value_or(false))
        reading.combine = Combine::Total;
}

std::vector<Combine> combineChoices(const Reading &reading)
{
    if (reading.kind == Kind::YesNo && !reading.detail)
        return {Combine::Last, Combine::First, Combine::Highest, Combine::Lowest};
    std::vector<Combine> choices{Combine::Average, Combine::First, Combine::Last, Combine::Highest, Combine::Lowest};
    if (reading.kind == Kind::Number && reading.entry != Entry::Scale)
        choices.insert(choices.begin() + 1, Combine::Total);
    return choices;
}

Combine combineOf(const Reading &reading)
{
    const auto choices = combineChoices(reading);
    const bool fits = std::find(choices.begin(), choices.end(), reading.combine) != choices.end();
    return fits ? reading.combine : choices.front();
}

std::optional<bool> addsUp(const Reading &reading)
{
    const std::string name = lower(reading.name);
    const std::string unit = lower(trimmed(reading.unit));
    const auto isUnit = [&unit](std::initializer_list<std::string_view> units) {
        return std::find(units.begin(), units.end(), std::string_view(unit)) != units.end();
    };
    // These come first: an average amount doesn't add up.
    if (name == "open" || name == "high" || name == "low" || name == "close"
        || containsAny(name, {"average", "weight", "temperature", "heart", "pulse", "pressure", "rating", "score", "level",
                              "price", "height", "bmi", "humidity", "glucose", "oxygen", "balance", "speed", "percent"})
        || unit.find('/') != std::string::npos
        || isUnit({"kg", "lb", "lbs", "%", "\u00b0c", "\u00b0f", "bpm", "mmhg", "cm"}))
        return false;
    if (containsAny(name, {"steps", "coffee", "amount", "cost", "spent", "spending", "expense", "purchase", "cups", "glasses",
                           "drinks", "calories"})
        || isUnit({"steps", "cups", "glasses", "drinks", "kcal", "cal", "$", "\u20ac", "\u00a3"}))
        return true;
    return std::nullopt;
}

bool combinedAnswer(const std::vector<std::pair<When, bool>> &answers, Combine how)
{
    const auto isYes = [](const std::pair<When, bool> &answer) { return answer.second; };
    if (how == Combine::First)
        return answers.front().second;
    if (how == Combine::Lowest)
        return std::all_of(answers.begin(), answers.end(), isYes);
    // Without times, nothing says which one was last.
    if (how == Combine::Highest || answers.back().first.isWholeDay())
        return std::any_of(answers.begin(), answers.end(), isYes);
    return answers.back().second;
}

static DailyValues dailyAnswers(const std::vector<Record> &records, const Reading &reading)
{
    Reading scale = reading;
    scale.kind = reading.detail.value_or(Kind::YesNo);
    struct Values
    {
        std::vector<double> figures;
        std::vector<std::pair<When, bool>> answers; // the same as yes or no, with those logged that way
    };
    std::map<Day, Values> days;
    for (const Record &record : records) {
        const auto answer = reading.value(record.text);
        if (!answer)
            continue;
        Values &values = days[record.when.day];
        values.answers.emplace_back(record.when, *answer == 1);
        if (!scale.canBeCharted() || readYesNoWord(record.text))
            continue;
        if (const auto figure = scale.value(record.text))
            values.figures.push_back(*figure);
    }
    const YesRule rule = settled(scale, {});
    DailyValues result;
    for (const auto &[day, values] : days) {
        if (values.figures.size() < values.answers.size()) {
            result[day] = combinedAnswer(values.answers, reading.combine);
        } else {
            const double figure = combined(values.figures, combineOf(scale));
            result[day] = rule.allows(scale.kind == Kind::Mood ? moodAnswerLevel(figure) : figure);
        }
    }
    return result;
}

// Where the user said so, the days between the first and the last record that have none are
// zero, or a no. Nobody knows what was before and after that.
static DailyValues withNone(DailyValues days, const Reading &reading)
{
    if (days.empty() || !reading.canBeNone() || reading.medication.unmarked != Unmarked::Skipped)
        return days;
    const Day last = days.rbegin()->first;
    for (int number = days.begin()->first.number(); number < last.number(); ++number)
        days.emplace(Day(number), 0);
    return days;
}

DailyValues daily(const std::vector<Record> &records, const Reading &reading)
{
    if (reading.kind == Kind::YesNo)
        return withNone(dailyAnswers(records, reading), reading);
    std::map<Day, std::vector<double>> days;
    for (const Record &record : records) {
        if (const auto value = reading.value(record.text))
            days[record.when.day].push_back(*value);
    }
    DailyValues result;
    for (const auto &[day, values] : days)
        result[day] = combined(values, combineOf(reading));
    return withNone(std::move(result), reading);
}

DailyValues dailyWords(const std::vector<Record> &records, std::vector<std::string> &words)
{
    DailyValues result;
    std::map<std::string, std::size_t> places;
    for (const Record &record : records) {
        const std::string word = simplified(record.text);
        if (word.empty())
            continue;
        const auto [place, isNew] = places.try_emplace(word, words.size());
        if (isNew)
            words.push_back(word);
        result[record.when.day] = static_cast<double>(place->second);
    }
    return result;
}

}
