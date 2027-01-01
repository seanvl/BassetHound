// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "operations.h"

#include "spans.h"
#include "text.h"

#include <algorithm>
#include <set>

namespace basset {

namespace {
constexpr int Minute = 60 * 1000;
constexpr int MinutesInDay = 24 * 60;

struct Value
{
    When when;
    std::string word; // as it is compared with other words
    std::optional<double> number;
};

bool isList(ValueType type)
{
    return type == ValueType::YesNo || type == ValueType::Ordered || type == ValueType::Words;
}

bool hasNumbers(const Nature &nature)
{
    return !nature.values.empty()
        && std::all_of(nature.values.begin(), nature.values.end(), [](const ListValue &value) { return value.number; });
}

std::string asWord(std::string_view text, const Nature &nature)
{
    if (nature.type == ValueType::YesNo) {
        const auto answer = readYesNo(text);
        return !answer ? std::string() : *answer ? "yes" : "no";
    }
    return lower(simplified(text));
}

std::optional<std::size_t> placeOf(const std::string &word, const Nature &nature)
{
    for (std::size_t i = 0; i < nature.values.size(); ++i) {
        if (lower(simplified(nature.values[i].name)) == word)
            return i;
    }
    return std::nullopt;
}

// The words that are meant, with those of a group for its name.
std::set<std::string> wordsFor(const std::vector<std::string> &chosen, const Nature &nature)
{
    std::set<std::string> words;
    for (const std::string &name : chosen) {
        const std::string word = asWord(name, nature);
        if (!word.empty())
            words.insert(word);
        const std::string group = lower(simplified(name));
        for (const ListValue &value : nature.values) {
            if (std::any_of(value.groups.begin(), value.groups.end(),
                            [&](const std::string &one) { return lower(simplified(one)) == group; }))
                words.insert(asWord(value.name, nature));
        }
    }
    return words;
}

// Whether the entries have an order within the day. Two that are the same need none.
bool isOrdered(const std::vector<Value> &entries)
{
    if (std::all_of(entries.begin(), entries.end(), [&](const Value &entry) {
            return entry.word == entries.front().word && entry.number == entries.front().number;
        }))
        return true;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].when.isWholeDay() || (i > 0 && entries[i].when == entries[i - 1].when))
            return false;
    }
    return true;
}

std::optional<double> mostCommon(const std::vector<Value> &entries)
{
    std::map<double, int> counts;
    for (const Value &entry : entries)
        ++counts[*entry.number];
    const auto most = std::max_element(counts.begin(), counts.end(),
                                       [](const auto &a, const auto &b) { return a.second < b.second; });
    const auto ties = std::count_if(counts.begin(), counts.end(),
                                    [&](const auto &count) { return count.second == most->second; });
    return ties == 1 ? std::optional(most->first) : std::nullopt;
}

// Nothing is halfway between two words, so there it is the lower one.
double middle(std::vector<double> numbers, bool canBeBetween)
{
    std::sort(numbers.begin(), numbers.end());
    const std::size_t upper = numbers.size() / 2;
    if (numbers.size() % 2 == 1)
        return numbers[upper];
    return canBeBetween ? (numbers[upper - 1] + numbers[upper]) / 2 : numbers[upper - 1];
}

std::optional<double> figure(Operation operation, const std::vector<Value> &entries, const Nature &nature,
                             const std::set<std::string> &chosen)
{
    const auto isChosen = [&](const Value &entry) { return chosen.count(entry.word) > 0; };
    const auto count = [&] { return static_cast<double>(std::count_if(entries.begin(), entries.end(), isChosen)); };
    std::vector<double> numbers;
    for (const Value &entry : entries) {
        if (entry.number)
            numbers.push_back(*entry.number);
    }
    switch (operation) {
    case Operation::Count:
        return chosen.empty() ? static_cast<double>(entries.size()) : count();
    case Operation::CountDifferent: {
        std::set<std::string> words;
        for (const Value &entry : entries)
            words.insert(entry.word);
        return static_cast<double>(words.size());
    }
    case Operation::First:
        return isOrdered(entries) ? entries.front().number : std::nullopt;
    case Operation::Last:
        if (nature.type == ValueType::YesNo) {
            std::vector<std::pair<When, bool>> answers;
            for (const Value &entry : entries)
                answers.emplace_back(entry.when, *entry.number > 0);
            return combinedAnswer(answers, Combine::Last) ? 1 : 0;
        }
        return isOrdered(entries) ? entries.back().number : std::nullopt;
    case Operation::MostCommon:
        return mostCommon(entries);
    case Operation::Highest:
        return combined(numbers, Combine::Highest);
    case Operation::Lowest:
        return combined(numbers, Combine::Lowest);
    case Operation::Middle:
        return middle(std::move(numbers), nature.type == ValueType::Number);
    case Operation::Average:
    case Operation::Sum:
        if (nature.type != ValueType::Number) {
            for (double &number : numbers)
                number = *nature.values[static_cast<std::size_t>(number)].number;
        }
        return combined(numbers, operation == Operation::Sum ? Combine::Total : Combine::Average);
    case Operation::Any:
        return count() > 0 ? 1 : 0;
    case Operation::All:
        return count() == static_cast<double>(entries.size()) ? 1 : 0;
    case Operation::Percent:
        return 100 * count() / static_cast<double>(entries.size());
    case Operation::Change:
    case Operation::Inside:
    case Operation::Length:
        break; // they look at more than one day
    }
    return std::nullopt;
}

// The first day has no reading before it, so nothing can be told about it either.
void addChanges(DayFigures &result, const std::map<Day, std::vector<Value>> &days, bool isCounter)
{
    std::optional<double> before;
    for (const auto &[day, entries] : days) {
        if (!isOrdered(entries)) {
            result.untold.push_back(day);
            before.reset();
            continue;
        }
        bool wentDown = false;
        std::optional<double> last = before;
        for (const Value &entry : entries) {
            wentDown = wentDown || (last && *entry.number < *last);
            last = entry.number;
        }
        if (!before || (isCounter && wentDown))
            result.untold.push_back(day);
        else
            result.days[day] = *last - *before;
        before = last;
    }
}

DayFigures workSpans(Operation operation, const std::vector<Record> &records, Day until)
{
    DayFigures result;
    if (records.empty())
        return result;
    if (operation == Operation::Inside) {
        result.days = spanDays(records, records.front().when.day, until);
        return result;
    }
    for (const Record &record : records) {
        const Day first = record.when.day;
        const auto last = spanEnd(record, until);
        if (!last)
            ++result.unread;
        else if (operation == Operation::Count)
            ++result.days[first];
        else if (record.text == StillGoing)
            result.untold.push_back(first); // its length isn't known yet
        else
            result.days[first] += last->number() - first.number() + 1;
    }
    // One of two spans is not the length of both.
    for (const Day day : result.untold)
        result.days.erase(day);
    return result;
}
}

bool fits(Operation operation, const Nature &nature)
{
    const ValueType type = nature.type;
    if (nature.timing == Timing::Span)
        return operation == Operation::Count || operation == Operation::Inside || operation == Operation::Length;
    const bool isNumber = type == ValueType::Number;
    const bool isWordWithNumber = (type == ValueType::Ordered || type == ValueType::Words) && hasNumbers(nature);
    const bool hasOrder = isNumber || type == ValueType::Ordered || type == ValueType::TimeOfDay;
    switch (operation) {
    case Operation::Count:
        return true;
    case Operation::CountDifferent:
        return type == ValueType::Ordered || type == ValueType::Words;
    case Operation::First:
        return nature.timing == Timing::Moment && (hasOrder || isList(type));
    case Operation::Last:
        // The one that lasts until the next day is the last one.
        return (nature.timing == Timing::Moment || nature.timing == Timing::UntilNext) && (hasOrder || isList(type));
    case Operation::MostCommon:
        return isNumber || isList(type);
    case Operation::Highest:
    case Operation::Lowest:
    case Operation::Middle:
        return hasOrder;
    case Operation::Average:
        return (isNumber && nature.adding != Adding::Counter) || isWordWithNumber;
    case Operation::Sum:
        return (isNumber || isWordWithNumber) && nature.adding == Adding::AddsUp && nature.timing != Timing::UntilNext;
    case Operation::Change:
        return isNumber;
    case Operation::Any:
    case Operation::All:
    case Operation::Percent:
        return isList(type);
    case Operation::Inside:
    case Operation::Length:
        return false;
    }
    return false;
}

std::vector<Operation> operationsFor(const Nature &nature)
{
    std::vector<Operation> operations;
    for (int i = 0; i <= static_cast<int>(Operation::Length); ++i) {
        if (fits(static_cast<Operation>(i), nature))
            operations.push_back(static_cast<Operation>(i));
    }
    return operations;
}

std::optional<double> numberFor(std::string_view text, const Nature &nature, const Reading &reading)
{
    switch (nature.type) {
    case ValueType::Number:
        return reading.value(text);
    case ValueType::YesNo: {
        const auto answer = readYesNo(text);
        return answer ? std::optional(*answer ? 1.0 : 0.0) : std::nullopt;
    }
    case ValueType::Ordered:
    case ValueType::Words: {
        const auto place = placeOf(asWord(text, nature), nature);
        return place ? std::optional(static_cast<double>(*place)) : std::nullopt;
    }
    case ValueType::TimeOfDay: {
        const auto time = readTime(text);
        if (!time)
            return std::nullopt;
        const double minutes = static_cast<double>(*time) / Minute;
        return minutes < nature.dayStartsAt ? minutes + MinutesInDay : minutes;
    }
    case ValueType::Text:
    case ValueType::Nothing:
        break;
    }
    return std::nullopt;
}

DayFigures work(Operation operation, const std::vector<Record> &records, const Nature &nature, const Reading &reading,
                Day until, const std::vector<std::string> &chosen)
{
    const bool needsChosen =
        operation == Operation::Any || operation == Operation::All || operation == Operation::Percent;
    if (!fits(operation, nature) || (needsChosen && chosen.empty()))
        return {};
    if (nature.timing == Timing::Span)
        return workSpans(operation, records, until);

    const auto words = isList(nature.type) ? wordsFor(chosen, nature) : std::set<std::string>();
    if (isList(nature.type) && words.empty() && !chosen.empty())
        return {}; // or it would count everything
    // Counting needs no number, and so a word that isn't in the list counts too.
    const bool needsNumber = !needsChosen && operation != Operation::Count && operation != Operation::CountDifferent;
    DayFigures result;
    std::map<Day, std::vector<Value>> days;
    std::set<Day> unread;
    for (const Record &record : records) {
        Value entry{record.when, asWord(record.text, nature), numberFor(record.text, nature, reading)};
        const bool canBeEmpty = nature.type == ValueType::Nothing || nature.type == ValueType::Text;
        const bool isMissing = isList(nature.type) ? entry.word.empty() : !canBeEmpty && !entry.number;
        if (isMissing || (needsNumber && !entry.number)) {
            ++result.unread;
            unread.insert(record.when.day);
        } else {
            days[record.when.day].push_back(std::move(entry));
        }
    }
    // Something was there, so such a day is not an empty one.
    for (const Day day : unread) {
        if (!days.count(day))
            result.untold.push_back(day);
    }
    const auto isEmpty = [&](Day day) { return !days.count(day) && !unread.count(day); };

    if (operation == Operation::Change) {
        addChanges(result, days, nature.adding == Adding::Counter);
        std::sort(result.untold.begin(), result.untold.end());
        return result;
    }
    for (const auto &[day, entries] : days) {
        if (const auto value = figure(operation, entries, nature, words))
            result.days[day] = *value;
        else
            result.untold.push_back(day);
    }
    std::sort(result.untold.begin(), result.untold.end());
    if (days.empty())
        return result;
    const Day first = days.begin()->first;
    if (nature.timing == Timing::UntilNext && operation == Operation::Last) {
        std::optional<double> now;
        for (int i = first.number(); i <= until.number(); ++i) {
            const Day day(i);
            if (!isEmpty(day)) {
                const auto it = result.days.find(day);
                now = it == result.days.end() ? std::nullopt : std::optional(it->second);
            } else if (now) {
                result.days[day] = *now;
            }
        }
    }
    const bool isNoneZero = operation == Operation::Count || operation == Operation::CountDifferent
        || operation == Operation::Sum || operation == Operation::Any;
    if (nature.emptyIsNone && nature.timing != Timing::UntilNext && isNoneZero) {
        for (int i = first.number(); i < days.rbegin()->first.number(); ++i) {
            if (isEmpty(Day(i)))
                result.days[Day(i)] = 0;
        }
    }
    return result;
}

std::vector<WordCount> wordsIn(const std::vector<Record> &records, const Nature &nature)
{
    std::vector<WordCount> words;
    std::map<std::string, std::size_t> places;
    for (const ListValue &value : nature.values) {
        if (places.emplace(asWord(value.name, nature), words.size()).second)
            words.push_back({value.name});
    }
    for (const Record &record : records) {
        const std::string word = asWord(record.text, nature);
        if (word.empty())
            continue;
        const auto [place, isNew] = places.emplace(word, words.size());
        if (isNew)
            words.push_back({simplified(record.text), 0, false});
        ++words[place->second].count;
    }
    return words;
}

std::optional<Nature> natureOf(const Reading &reading)
{
    Nature nature;
    if (reading.entry == Entry::Span)
        nature.timing = Timing::Span;
    switch (reading.kind) {
    case Kind::Mood:
        break; // a number, so that it has an average
    case Kind::Number:
        if (reading.entry != Entry::Scale
            && (combineOf(reading) == Combine::Total || addsUp(reading).value_or(false)))
            nature.adding = Adding::AddsUp;
        break;
    case Kind::YesNo:
        nature.type = ValueType::YesNo;
        break;
    case Kind::Category:
        nature.type = ValueType::Words;
        break;
    case Kind::Note:
    case Kind::LeaveOut:
        nature.type = ValueType::Text;
        break;
    case Kind::Medication:
        return std::nullopt;
    }
    return nature;
}

Operation operationOf(const Reading &reading)
{
    const bool isAnswer = reading.kind == Kind::YesNo;
    switch (combineOf(reading)) {
    case Combine::Average:
        return Operation::Average;
    case Combine::Total:
        return Operation::Sum;
    case Combine::First:
        return Operation::First;
    case Combine::Last:
        return Operation::Last;
    case Combine::Highest:
        return isAnswer ? Operation::Any : Operation::Highest;
    case Combine::Lowest:
        return isAnswer ? Operation::All : Operation::Lowest;
    }
    return Operation::Average;
}

}
