// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "yesno.h"

#include "medication.h"

#include <algorithm>
#include <cmath>

namespace basset {

bool YesRule::isEmpty() const
{
    return !from && !below && words.empty() && yes.empty() && no.empty() && others.items().empty();
}

double sensibleStep(double range)
{
    return range > 0 ? std::pow(10, std::floor(std::log10(range / 20))) : 1;
}

double suggestedFrom(const DailyValues &values)
{
    if (values.empty())
        return 0;
    std::vector<double> sorted;
    sorted.reserve(values.size());
    for (const auto &[day, value] : values)
        sorted.push_back(value);
    std::sort(sorted.begin(), sorted.end());
    const double lowest = sorted.front();
    const double middle = sorted[sorted.size() / 2];
    const auto higher = std::upper_bound(sorted.begin(), sorted.end(), lowest);
    if (higher == sorted.end())
        return lowest;
    if (middle <= lowest)
        return *higher;
    const double step = sensibleStep(sorted.back() - lowest);
    // Dividing by a whole number gives 7.4, where multiplying by 0.1 may not.
    const double round = step < 1 ? std::round(middle * std::round(1 / step)) / std::round(1 / step)
                                  : std::round(middle / step) * step;
    return round > lowest && round <= sorted.back() ? round : middle;
}

YesRule settled(const Reading &reading, const std::vector<Record> &records)
{
    YesRule rule = reading.yes;
    if (reading.kind == Kind::Mood) {
        rule.from = rule.from.value_or(1); // above Neutral
    } else if (reading.kind == Kind::Number && !rule.from) {
        // The upper half of a scale, whatever was picked so far.
        rule.from = reading.entry == Entry::Scale ? std::floor((reading.low + reading.high) / 2) + 1
            : reading.entry == Entry::Count       ? 1 // it happened
                                                  : suggestedFrom(daily(records, reading));
    } else if (reading.kind == Kind::Category && rule.words.empty()) {
        std::vector<std::string> words;
        std::map<double, int> uses;
        for (const auto &[day, word] : dailyWords(records, words))
            ++uses[word];
        const auto most = std::max_element(uses.begin(), uses.end(),
                                           [](const auto &a, const auto &b) { return a.second < b.second; });
        if (most != uses.end())
            rule.words = {words[static_cast<std::size_t>(most->first)]};
    }
    return rule;
}

YesDays yesDays(const DailyValues &values, const YesRule &rule)
{
    YesDays days;
    for (const auto &[day, value] : values)
        days.emplace_hint(days.end(), day, rule.allows(value));
    return days;
}

YesDays yesDays(const std::vector<Record> &records, const Reading &reading)
{
    YesDays days;
    if (reading.kind == Kind::Category) {
        const YesRule rule = settled(reading, records);
        std::vector<std::string> words;
        for (const auto &[day, word] : dailyWords(records, words)) {
            const std::string &text = words[static_cast<std::size_t>(word)];
            days[day] = std::find(rule.words.begin(), rule.words.end(), text) != rule.words.end();
        }
    } else if (reading.kind == Kind::Medication) {
        // A skipped dose shows, also on a day when another one was taken.
        const Course course = courseOf(records, reading);
        if (!course.days.empty()) {
            const Day last(course.days.rbegin()->first.number() + course.usualGap - 1);
            for (const auto &[day, taken] : takenDays(course, course.days.begin()->first, last))
                days[day] = taken > 0;
        }
    } else if (reading.kind == Kind::YesNo) {
        for (const auto &[day, value] : daily(records, reading))
            days[day] = value >= 0.5;
    } else if (reading.canBeCharted()) {
        const YesRule rule = settled(reading, records);
        const auto isYes = [&](double value) {
            return rule.allows(reading.kind == Kind::Mood ? moodAnswerLevel(value) : value);
        };
        for (const auto &[day, value] : daily(records, reading))
            days[day] = isYes(value);
        // From when it was logged as yes or no. Such a day may also have numbers.
        std::map<Day, std::vector<std::pair<When, bool>>> answered;
        for (const Record &record : records) {
            if (readYesNoWord(record.text))
                answered[record.when.day];
        }
        if (!answered.empty()) {
            for (const Record &record : records) {
                const auto it = answered.find(record.when.day);
                if (it == answered.end())
                    continue;
                if (const auto word = readYesNoWord(record.text))
                    it->second.emplace_back(record.when, *word);
                else if (const auto value = reading.value(record.text))
                    it->second.emplace_back(record.when, isYes(*value));
            }
            for (const auto &[day, answers] : answered)
                days[day] = combinedAnswer(answers, reading.combine);
        }
    }
    return days;
}

const std::vector<Day> &Mix::against() const
{
    static const std::vector<Day> none;
    if (days() < PatternDays)
        return none;
    // Exactly 7 of 10 has to count, whatever rounding does.
    constexpr double Tiny = 1e-9;
    return share() >= PatternShare - Tiny ? no : share() <= 1 - PatternShare + Tiny ? yes : none;
}

Mixes mixesOf(const YesDays &first, const std::vector<YesDays> &others, Day from, Day to)
{
    Mixes result;
    std::map<std::vector<bool>, Mix> found;
    for (int number = from.number(); number <= to.number(); ++number) {
        const Day day(number);
        const auto it = first.find(day);
        std::vector<bool> answers;
        for (const YesDays &other : others) {
            if (const auto answer = other.find(day); answer != other.end())
                answers.push_back(answer->second);
        }
        if (it == first.end() || answers.size() != others.size()) {
            ++result.leftOut;
            continue;
        }
        Mix &mix = found[answers];
        (it->second ? mix.yes : mix.no).push_back(day);
        mix.answers = std::move(answers);
    }
    for (auto &[answers, mix] : found)
        result.mixes.push_back(std::move(mix));
    std::stable_sort(result.mixes.begin(), result.mixes.end(), [](const Mix &a, const Mix &b) {
        return a.share() != b.share() ? a.share() > b.share() : a.days() > b.days();
    });
    return result;
}

}
