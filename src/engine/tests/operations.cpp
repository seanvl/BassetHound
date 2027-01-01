// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Which operations fit which data, and the figure that each of them gives for a day.

#include "check.h"
#include "operations.h"
#include "text.h"

#include <random>

using namespace basset;

static const Day Monday = *Day::from(2026, 3, 2);
static const Day Tuesday(Monday.number() + 1);
static const Day Wednesday(Monday.number() + 2);
static const Day Thursday(Monday.number() + 3);

static Record at(Day day, int hour, const std::string &text)
{
    return {{day, hour < 0 ? When::WholeDay : hour * 60 * 60 * 1000}, text};
}

// "2026-03-02=3 2026-03-03=?", with ? for a day that can't be told.
static std::string shown(const DayFigures &figures)
{
    std::map<Day, std::string> days;
    for (const auto &[day, value] : figures.days)
        days[day] = plain(value, 4);
    for (const Day day : figures.untold)
        days[day] = days.count(day) ? "both" : "?";
    std::string text;
    for (const auto &[day, value] : days)
        text += (text.empty() ? "" : " ") + std::to_string(day.number() - Monday.number()) + "=" + value;
    return text;
}

static Nature nature(ValueType type, Timing timing = Timing::Moment, Adding adding = Adding::DoesNotAddUp)
{
    Nature one;
    one.type = type;
    one.timing = timing;
    one.adding = adding;
    return one;
}

static std::string figures(Operation operation, const std::vector<Record> &records, const Nature &nature,
                           const std::vector<std::string> &chosen = {}, Day until = Thursday)
{
    return shown(work(operation, records, nature, Reading(), until, chosen));
}

static void onlyWhatFits()
{
    const Nature weight = nature(ValueType::Number);
    CHECK(!fits(Operation::Sum, weight));
    CHECK(fits(Operation::Average, weight));
    const Nature steps = nature(ValueType::Number, Timing::WholeDay, Adding::AddsUp);
    CHECK(fits(Operation::Sum, steps));
    CHECK(!fits(Operation::First, steps)); // no times
    const Nature meter = nature(ValueType::Number, Timing::Moment, Adding::Counter);
    CHECK(fits(Operation::Change, meter));
    CHECK(!fits(Operation::Sum, meter));
    CHECK(!fits(Operation::Average, meter));
    const Nature places = nature(ValueType::Words);
    CHECK(fits(Operation::CountDifferent, places));
    CHECK(fits(Operation::Percent, places));
    CHECK(!fits(Operation::Highest, places));
    CHECK(!fits(Operation::Average, places));
    CHECK(!fits(Operation::Average, nature(ValueType::TimeOfDay)));
    CHECK(fits(Operation::Middle, nature(ValueType::TimeOfDay)));
    Nature severity = nature(ValueType::Ordered);
    severity.values = {{"Low"}, {"High"}};
    CHECK(!fits(Operation::Average, severity));
    severity.values = {{"Low", 1}, {"High", 3}};
    CHECK(fits(Operation::Average, severity));
    SAME(operationsFor(nature(ValueType::Text)).size(), size_t(1));
    SAME(operationsFor(nature(ValueType::Nothing)).size(), size_t(1));
    SAME(operationsFor(nature(ValueType::Number, Timing::Span)).size(), size_t(3));
    // What doesn't fit gives nothing, and doesn't make something up.
    SAME(figures(Operation::Sum, {at(Monday, 8, "70")}, weight), "");
    SAME(figures(Operation::Percent, {at(Monday, 8, "Home")}, places), "");
}

static void numbers()
{
    const Nature amounts = nature(ValueType::Number, Timing::Moment, Adding::AddsUp);
    const std::vector<Record> records{at(Monday, 8, "3"), at(Monday, 9, "1"), at(Monday, 10, "1"), at(Monday, 12, "5"),
                                      at(Wednesday, 9, "2")};
    SAME(figures(Operation::Count, records, amounts), "0=4 2=1");
    SAME(figures(Operation::Sum, records, amounts), "0=10 2=2");
    SAME(figures(Operation::Average, records, amounts), "0=2.5 2=2");
    SAME(figures(Operation::First, records, amounts), "0=3 2=2");
    SAME(figures(Operation::Last, records, amounts), "0=5 2=2");
    SAME(figures(Operation::Highest, records, amounts), "0=5 2=2");
    SAME(figures(Operation::Lowest, records, amounts), "0=1 2=2");
    SAME(figures(Operation::Middle, records, amounts), "0=2 2=2");
    SAME(figures(Operation::MostCommon, records, amounts), "0=1 2=2");
    // As often as another one is not the most common.
    SAME(figures(Operation::MostCommon, {at(Monday, 8, "3"), at(Monday, 9, "1")}, amounts), "0=?");
    // Without a time, nothing says which one was last, unless they are the same.
    SAME(figures(Operation::Last, {at(Monday, -1, "3"), at(Monday, -1, "1"), at(Tuesday, -1, "4"),
                                     at(Tuesday, -1, "4")},
                 amounts), "0=? 1=4");
    SAME(figures(Operation::Last, {at(Monday, 8, "3"), at(Monday, 8, "1")}, amounts), "0=?");
    const DayFigures unread = work(Operation::Sum, {at(Monday, 8, "3"), at(Monday, 9, "lots")}, amounts,
                                   Reading(), Thursday);
    SAME(shown(unread), "0=3");
    SAME(unread.unread, 1);
}

static void emptyDays()
{
    Nature amounts = nature(ValueType::Number, Timing::Moment, Adding::AddsUp);
    const std::vector<Record> records{at(Monday, 8, "3"), at(Wednesday, 9, "2")};
    SAME(figures(Operation::Sum, records, amounts), "0=3 2=2");
    amounts.emptyIsNone = true;
    SAME(figures(Operation::Sum, records, amounts), "0=3 1=0 2=2"); // and nothing after the last record
    SAME(figures(Operation::Count, records, amounts), "0=1 1=0 2=1");
    SAME(figures(Operation::Average, records, amounts), "0=3 2=2"); // of nothing there is none
    // A day with only a record that can't be read is not an empty one.
    SAME(figures(Operation::Sum, {at(Monday, 8, "3"), at(Tuesday, 8, "lots"), at(Wednesday, 9, "2")},
                 amounts), "0=3 1=? 2=2");
    Nature answers = nature(ValueType::YesNo);
    answers.emptyIsNone = true;
    SAME(figures(Operation::Any, {at(Monday, 8, "yes"), at(Wednesday, 8, "no")}, answers, {"yes"}), "0=1 1=0 2=0");
}

static void changes()
{
    const Nature meter = nature(ValueType::Number, Timing::Moment, Adding::Counter);
    const std::vector<Record> records{at(Monday, 8, "100"), at(Tuesday, 8, "104"), at(Tuesday, 20, "110"),
                                      at(Wednesday, 8, "3"), at(Thursday, 8, "8")};
    // The first one has nothing before it, and a replaced meter starts again.
    SAME(figures(Operation::Change, records, meter), "0=? 1=10 2=? 3=5");
    SAME(figures(Operation::Change, records, nature(ValueType::Number)), "0=? 1=10 2=-107 3=5");
    // It went down and up again within a day.
    SAME(figures(Operation::Change, {at(Monday, 8, "100"), at(Tuesday, 8, "2"), at(Tuesday, 9, "120")},
                 meter), "0=? 1=?");
}

static void lists()
{
    Nature severity = nature(ValueType::Ordered);
    severity.values = {{"Low", 1}, {"Medium", 2}, {"High", 5}};
    const std::vector<Record> records{at(Monday, 8, "High"), at(Monday, 9, "low"), at(Monday, 10, " Low "),
                                      at(Monday, 11, "Medium"), at(Tuesday, 9, "High")};
    SAME(figures(Operation::Middle, records, severity), "0=0 1=2"); // the lower one of Low and Medium
    SAME(figures(Operation::Highest, records, severity), "0=2 1=2");
    SAME(figures(Operation::MostCommon, records, severity), "0=0 1=2");
    SAME(figures(Operation::Average, records, severity), "0=2.25 1=5");
    SAME(figures(Operation::CountDifferent, records, severity), "0=3 1=1");
    SAME(figures(Operation::Percent, records, severity, {"Low"}), "0=50 1=0");
    SAME(figures(Operation::All, records, severity, {"High", "Medium"}), "0=0 1=1");

    // Each category counts, also when another one came later that day.
    const Nature categories = nature(ValueType::Words, Timing::WholeDay);
    const std::vector<Record> bought{at(Monday, -1, "Restaurant"), at(Monday, -1, "Sundries"),
                                     at(Monday, -1, "Restaurant"),
                                     at(Monday, -1, "Groceries"), at(Wednesday, -1, "Fuel")};
    SAME(figures(Operation::Count, bought, categories), "0=4 2=1");
    SAME(figures(Operation::Count, bought, categories, {"restaurant"}), "0=2 2=0");
    SAME(figures(Operation::Any, bought, categories, {"Restaurant"}), "0=1 2=0");
    SAME(figures(Operation::Any, bought, categories, {"Fuel", "Groceries"}), "0=1 2=1");
}

static void groups()
{
    Nature status = nature(ValueType::Words, Timing::WholeDay);
    status.values = {{"Open", 3, {"Not fixed", "Active"}}, {"Deferred", 1, {"Not fixed"}}, {"Closed", 0}};
    const std::vector<Record> records{at(Monday, -1, "Open"), at(Monday, -1, "deferred"), at(Monday, -1, "Closed"),
                                      at(Monday, -1, "On  hold"), at(Tuesday, -1, "Closed")};
    SAME(figures(Operation::Count, records, status, {"not fixed"}), "0=2 1=0");
    SAME(figures(Operation::Count, records, status, {"Active", "Not fixed"}), "0=2 1=0"); // never twice
    SAME(figures(Operation::Percent, records, status, {"Deferred"}), "0=25 1=0");
    SAME(figures(Operation::Count, records, status, {" "}), "");

    std::string words;
    for (const WordCount &word : wordsIn(records, status))
        words += word.name + (word.isListed ? " " : " (new) ") + std::to_string(word.count) + "; ";
    SAME(words, "Open 1; Deferred 1; Closed 2; On hold (new) 1; ");

    // Weights are summed only when they add up, and a word without one is left out.
    CHECK(!fits(Operation::Sum, status));
    status.adding = Adding::AddsUp;
    SAME(figures(Operation::Sum, records, status), "0=4 1=0");
    SAME(work(Operation::Sum, records, status, Reading(), Thursday).unread, 1);
    status.values[2].number.reset();
    CHECK(!fits(Operation::Sum, status));
}

static void answers()
{
    const Nature yesNo = nature(ValueType::YesNo);
    const std::vector<Record> records{at(Monday, 8, "Yes"), at(Monday, 9, "no"), at(Tuesday, 9, "y")};
    SAME(figures(Operation::Last, records, yesNo), "0=0 1=1");
    SAME(figures(Operation::Any, records, yesNo, {"yes"}), "0=1 1=1");
    SAME(figures(Operation::Percent, records, yesNo, {"Yes"}), "0=50 1=100");
    // Without times, one yes is enough.
    SAME(figures(Operation::Last, {at(Monday, -1, "yes"), at(Monday, -1, "no")}, yesNo), "0=1");
}

static void timesOfDay()
{
    Nature bedtime = nature(ValueType::TimeOfDay);
    bedtime.dayStartsAt = 18 * 60;
    const std::vector<Record> records{at(Monday, 1, "23:30"), at(Monday, 2, "0:30"), at(Monday, 3, "11:50 PM")};
    SAME(figures(Operation::Lowest, records, bedtime), "0=1410");
    SAME(figures(Operation::Highest, records, bedtime), "0=1470"); // later than 23:30
    SAME(figures(Operation::Middle, records, bedtime), "0=1430");
}

static void lasting()
{
    const Nature rate = nature(ValueType::Number, Timing::UntilNext);
    SAME(figures(Operation::Last, {at(Monday, -1, "4"), at(Wednesday, -1, "3.5")}, rate), "0=4 1=4 2=3.5 3=3.5");
    SAME(figures(Operation::Last, {at(Monday, -1, "4"), at(Wednesday, -1, "3.5")}, rate, {}, Tuesday), "0=4 1=4 2=3.5");
    // After a day with two rates, nobody knows which one lasts.
    SAME(figures(Operation::Last, {at(Monday, -1, "4"), at(Tuesday, -1, "3"), at(Tuesday, -1, "2")}, rate), "0=4 1=?");

    SAME(figures(Operation::Last, {at(Monday, -1, "4"), at(Tuesday, -1, "unclear")}, rate), "0=4 1=?");

    const Nature trips = nature(ValueType::Nothing, Timing::Span);
    const std::vector<Record> records{at(Monday, -1, "2026-03-03"), at(Thursday, -1, "still going")};
    SAME(figures(Operation::Inside, records, trips), "0=1 1=1 2=0 3=1");
    SAME(figures(Operation::Count, records, trips), "0=1 3=1");
    SAME(figures(Operation::Length, records, trips), "0=2 3=?");
}

// The operations give what the app shows today, for made-up records with times.
static void sameAsToday()
{
    std::mt19937 random(7);
    for (int run = 0; run < 200; ++run) {
        Reading reading;
        reading.kind = run % 3 == 0 ? Kind::Mood : run % 3 == 1 ? Kind::Number : Kind::YesNo;
        reading.combine = static_cast<Combine>(random() % 6);
        std::vector<Record> records;
        for (int day = 0; day < 20; ++day) {
            for (int hour = 0, n = int(random() % 4); hour < n; ++hour) {
                const int value = int(random() % 5);
                records.push_back(at(Day(Monday.number() + day), hour, reading.kind == Kind::YesNo
                                     ? (value > 2 ? "yes" : "no") : plain(reading.kind == Kind::Mood ? value / 4.0 : value)));
            }
        }
        const auto is = natureOf(reading);
        CHECK(is.has_value());
        const Operation operation = operationOf(reading);
        CHECK(fits(operation, *is));
        const DayFigures now = work(operation, records, *is, reading, Thursday, {"yes"});
        CHECK(now.untold.empty());
        CHECK(now.days == daily(records, reading));
    }
}

int main()
{
    onlyWhatFits();
    numbers();
    emptyDays();
    changes();
    lists();
    groups();
    answers();
    timesOfDay();
    lasting();
    sameAsToday();
    return report();
}
