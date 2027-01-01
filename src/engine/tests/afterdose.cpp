// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Moods in the hours after a dose: which dose each goes with, and what goes with none.

#include "helpers.h"
#include "afterdose.h"
#include "text.h"

using namespace basset;

namespace {
When at(int day, int hour, int minute = 0)
{
    return {Day(day), (hour * 60 + minute) * 60 * 1000};
}

DataSet moods(std::vector<Record> records)
{
    DataSet set;
    set.reading.kind = Kind::Mood;
    set.records = std::move(records);
    return set;
}

DataSet doses(std::vector<Record> records)
{
    DataSet set;
    set.reading.kind = Kind::Medication;
    set.records = std::move(records);
    return set;
}

AfterDose found(const DataSet &mood, const DataSet &medication, const AfterChoices &choices = {})
{
    return afterDose(mood, mood.reading, medication, choices, Day(-1000), Day(1000));
}

// Such as "10 mg: 2 doses, 3 moods, 60 min, 0.5; ".
std::string inText(const AfterPart &part)
{
    std::string text;
    for (const AfterAmount &amount : part.amounts) {
        text += (amount.amounts.empty() ? "?" : inWords(amount.amounts)) + ": " + std::to_string(amount.doses) + " doses, "
            + std::to_string(amount.values) + " moods, " + std::to_string(amount.minutes) + " min, " + plain(amount.average) + "; ";
    }
    return text;
}

std::string leftOut(const AfterDose &after)
{
    return std::to_string(after.wholeDay) + " " + std::to_string(after.noDose) + " " + std::to_string(after.sameTime) + " "
        + std::to_string(after.noTime);
}
}

// The case from the design: as one average, this would be one good day.
static void morningAndEvening()
{
    const auto after = found(moods({{at(1, 9), "0.7"}, {at(1, 19), "0"}}), doses({{at(1, 8), "30 mg"}, {at(1, 18), "10 mg"}}));
    SAME(inText(after.morning), "30 mg: 1 doses, 1 moods, 60 min, 0.7; ");
    SAME(inText(after.later), "10 mg: 1 doses, 1 moods, 60 min, 0; ");
    SAME(leftOut(after), "0 0 0 0");
    SAME(after.used(), 2);
    CHECK(after.isPossible);
}

static void groupedByAmount()
{
    // Three moods after one dose count as one, so that a day with many doesn't decide.
    const auto after = found(moods({{at(1, 9), "0.2"}, {at(1, 10), "0.4"}, {at(1, 12), "0.6"}, {at(2, 9), "1"}, {at(3, 9), "-1"}}),
                             doses({{at(1, 8), "10 mg"}, {at(2, 8), "10 mg"}, {at(3, 8), "5 mg"}}));
    SAME(inText(after.morning), "5 mg: 1 doses, 1 moods, 60 min, -1; 10 mg: 2 doses, 4 moods, 120 min, 0.7; ");
    SAME(after.morning.pairs.size(), 3u);
    CHECK(after.morning.pairs[0].day == Day(1));
    NEAR(after.morning.pairs[0].first, 0.4, 1e-12);
    SAME(after.morning.pairs[0].second, 1.0);
    SAME(inText(after.later), "");
}

static void theLastDoseBefore()
{
    const auto pills = doses({{at(1, 8), "10 mg"}, {at(1, 11), "20 mg"}, {at(1, 22), "5 mg"}});
    // Not the one after it, and the evening before counts past midnight.
    SAME(inText(found(moods({{at(1, 10, 59), "1"}}), pills).morning), "10 mg: 1 doses, 1 moods, 179 min, 1; ");
    SAME(inText(found(moods({{at(1, 12), "1"}}), pills).morning), "20 mg: 1 doses, 1 moods, 60 min, 1; ");
    SAME(inText(found(moods({{at(2, 7), "1"}}), pills).later), "5 mg: 1 doses, 1 moods, 540 min, 1; ");
    // Also when only the mood is in the range of dates.
    const auto mood = moods({{at(1, 9), "1"}, {at(2, 7), "1"}, {at(3, 7), "1"}});
    const auto after = afterDose(mood, mood.reading, pills, {}, Day(2), Day(2));
    SAME(after.used(), 1);
    SAME(leftOut(after), "0 0 0 0");
}

static void leftOutAndCounted()
{
    const auto pills = doses({{at(1, 8), "10 mg"}});
    SAME(leftOut(found(moods({{at(1, 7), "1"}}), pills)), "0 1 0 0"); // before the first dose
    SAME(leftOut(found(moods({{at(1, 8), "1"}}), pills)), "0 0 1 0");
    SAME(leftOut(found(moods({{at(1, 20), "1"}}), pills)), "0 0 0 0"); // just 12 hours
    SAME(leftOut(found(moods({{at(1, 20, 1), "1"}}), pills)), "0 1 0 0");
    SAME(leftOut(found(moods({{at(1, 20, 1), "1"}}), pills, {24, 12})), "0 0 0 0");
    SAME(leftOut(found(moods({{{Day(1)}, "1"}}), pills)), "1 0 0 0");
    SAME(leftOut(found(moods({{at(1, 9), "no mood"}}), pills)), "0 0 0 0");
    // A health app gives a mood about a day a time too.
    auto mood = moods({{at(1, 9), "1"}, {at(1, 21), "-1"}});
    mood.aboutDay = {at(1, 21)};
    SAME(leftOut(found(mood, pills, {24, 12})), "1 0 0 0");
    SAME(found(mood, pills, {24, 12}).used(), 1);
}

static void skippedAndUnclearDoses()
{
    // A skipped dose is not matched, so the one before it still counts if it is in time.
    const auto skipped = doses({{at(1, 8), "10 mg"}, {at(1, 14), "skipped"}, {at(2, 8), "skipped"}});
    SAME(inText(found(moods({{at(1, 15), "1"}, {at(2, 9), "1"}}), skipped).morning), "10 mg: 1 doses, 1 moods, 420 min, 1; ");
    SAME(leftOut(found(moods({{at(1, 15), "1"}, {at(2, 9), "1"}}), skipped)), "0 1 0 0");

    // A dose without a time may have been the last one.
    const auto untimed = doses({{{Day(1)}, "20 mg"}, {at(1, 8), "10 mg"}, {at(2, 8), "10 mg"}, {{Day(3)}, "skipped"}});
    SAME(leftOut(found(moods({{at(1, 9), "1"}}), untimed)), "0 0 0 1");
    SAME(leftOut(found(moods({{at(2, 7), "1"}}), untimed)), "0 0 0 1");
    SAME(leftOut(found(moods({{at(2, 9), "1"}, {at(3, 9), "1"}}), untimed)), "0 1 0 0");

    // Two pills together are one dose, and when one doesn't say how much, nobody knows.
    const auto together = doses({{at(1, 8), "10 mg"}, {at(1, 8, 4), "20 mg"}, {at(2, 8), "10 mg"}, {at(2, 8, 1), "taken"}});
    SAME(inText(found(moods({{at(1, 9), "1"}, {at(2, 9), "0"}}), together).morning),
         "?: 1 doses, 1 moods, 59 min, 0; 30 mg: 1 doses, 1 moods, 56 min, 1; ");
    SAME(leftOut(found(moods({{at(1, 8, 2), "1"}}), together)), "0 0 1 0"); // in between
}

static void partsOfTheDay()
{
    const auto pills = doses({{at(1, 3, 59), "1 mg"}, {at(2, 4), "2 mg"}, {at(3, 11, 59), "3 mg"}, {at(4, 12), "4 mg"}});
    const auto mood = moods({{at(1, 5), "1"}, {at(2, 5), "1"}, {at(3, 13), "1"}, {at(4, 13), "1"}});
    const auto amounts = [](const AfterPart &part) {
        std::string text;
        for (const auto &amount : part.amounts)
            text += inWords(amount.amounts) + " ";
        return text;
    };
    SAME(amounts(found(mood, pills).morning), "2 mg 3 mg ");
    SAME(amounts(found(mood, pills).later), "1 mg 4 mg ");
    SAME(amounts(found(mood, pills, {12, 13}).morning), "2 mg 3 mg 4 mg ");
    // Before 1970 as well.
    const auto early = found(moods({{at(-3, 9), "1"}}), doses({{at(-3, 8), "1 mg"}}));
    SAME(inText(early.morning), "1 mg: 1 doses, 1 moods, 60 min, 1; ");
    CHECK(early.morning.pairs[0].day == Day(-3));
}

static void nothingToMatch()
{
    const auto timed = moods({{at(1, 9), "1"}});
    CHECK(!found(moods({}), doses({})).isPossible);
    CHECK(!found(timed, doses({})).isPossible);
    CHECK(!found(timed, doses({{{Day(1)}, "10 mg"}})).isPossible); // a file with only dates
    CHECK(!found(timed, doses({{at(1, 8), "skipped"}})).isPossible);
    CHECK(!found(moods({{{Day(1)}, "1"}}), doses({{at(1, 8), "10 mg"}})).isPossible);
    CHECK(found(timed, doses({{at(5, 8), "10 mg"}})).isPossible); // the user sees that none count
    SAME(inText(found(timed, doses({{at(5, 8), "10 mg"}})).morning), "");
}

int main()
{
    morningAndEvening();
    groupedByAmount();
    theLastDoseBefore();
    leftOutAndCounted();
    skippedAndUnclearDoses();
    partsOfTheDay();
    nothingToMatch();
    return report();
}
