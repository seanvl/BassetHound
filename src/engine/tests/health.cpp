// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Records from a health app: which day they belong to, and how they are read.

#include "entries.h"
#include "health.h"
#include "helpers.h"
#include "overlap.h"
#include "yesno.h"

using namespace basset;

namespace {
// A time in UTC, as a health app gives it.
std::int64_t at(int year, int month, int day, int hour, int minute = 0)
{
    return ((Day::from(year, month, day)->number() * 24LL + hour) * 60 + minute) * 60 * 1000;
}

ImportDraft read(const HealthRecords &records)
{
    FileError error;
    auto draft = readHealth(records, healthRecipe(), error);
    SAME(error.title, "");
    CHECK(draft.check().empty());
    return draft;
}

void moods()
{
    HealthRecords records;
    records.today = *Day::from(2026, 3, 10);
    // 1 AM in UTC is the evening before, five hours to the west.
    records.moods = {{{at(2026, 3, 2, 1), -300}, 1, false},
                     {{at(2026, 3, 3, 15), -300}, 0, false},
                     {{at(2026, 3, 3, 15), -300}, 1, false},
                     {{at(2026, 3, 3, 15), -300}, 1, true}};
    const auto draft = read(records);
    const auto sets = draft.dataSets();
    SAME(sets.size(), 1u);
    SAME(sets[0].reading.name, "Mood");
    // Happy or not at first, and the exact moods can be shown later.
    CHECK(sets[0].reading.kind == Kind::Mood && sets[0].reading.asYesNo);
    CHECK(sets[0].reading.isAboutMood());
    NEAR(*sets[0].reading.value("0.8987341772"), 0.8987341772, 1e-12);
    const auto days = yesDays({{{Day(0)}, "0.9"}, {{Day(1)}, "0"}, {{Day(2)}, "-0.5"}}, sets[0].reading);
    CHECK(days.at(Day(0)) && !days.at(Day(1)) && !days.at(Day(2))); // Neutral is not happy
    // A mood that changed in Health is noticed, also when both are happy.
    std::vector<Record> later = sets[0].records;
    later[1].text = "0.1";
    SAME(compare(sets[0], later, sets[0].reading).changed, 1);
    DataSet levels = sets[0];
    CHECK(canChangeTo(levels, Detail::Levels));
    changeTo(levels, Detail::Levels);
    SAME(*levels.reading.value("0.5"), 0.5);
    SAME(sets[0].records.size(), 4u);
    SAME(sets[0].records[0].when.toString(), "2026-03-01T20:00:00.000");
    // Three at one moment are all kept, also when they say the same about a day and a moment.
    SAME(sets[0].records[1].text, "0");
    SAME(sets[0].records[3].when.toString(), "2026-03-03T10:00:00.002");
    SAME(sets[0].aboutDay.size(), 1u);
    CHECK(sets[0].aboutDay[0] == sets[0].records[3].when);

    // All entries of a day count the same, whatever they are about.
    records.moods = {{{at(2026, 3, 3, 12), 0}, -0.5, true}, {{at(2026, 3, 3, 20), 0}, 0.8, false},
                     {{at(2026, 3, 4, 9), 0}, 0.25, false}, {{at(2026, 3, 4, 10), 0}, 0.25, false},
                     {{at(2026, 3, 4, 11), 0}, -0.8, true}};
    DataSet mixed = read(records).dataSets()[0];
    SAME(mixed.records.size(), 5u);
    const auto answers = yesDays(mixed.records, mixed.reading);
    SAME(answers.size(), 2u);
    CHECK(answers.at(*Day::from(2026, 3, 3)));
    CHECK(!answers.at(*Day::from(2026, 3, 4))); // the average is below 0, though most are above
    changeTo(mixed, Detail::Levels);
    NEAR(daily(mixed.records, mixed.reading).at(*Day::from(2026, 3, 3)), 0.15, 1e-9);
    CHECK(yesDays(mixed.records, mixed.reading) == answers);

    // The exact value stays, and the order they come in makes no difference.
    records.moods = {{{at(2026, 3, 4, 12), 60}, -0.4137931034, true}, {{at(2026, 3, 3, 12), 60}, 0.25, true}};
    const auto exact = read(records).dataSets();
    SAME(exact.size(), 1u);
    SAME(exact[0].records[0].text, "0.25");
    SAME(exact[0].records[1].text, "-0.4137931034");
}

void sleep()
{
    HealthRecords records;
    records.today = *Day::from(2026, 3, 4);
    const auto add = [&records](std::int64_t start, std::int64_t end) {
        records.sleep.push_back({{start, 0}, {end, 0}});
    };
    add(at(2026, 3, 1, 23), at(2026, 3, 2, 3));
    add(at(2026, 3, 2, 3, 30), at(2026, 3, 2, 7));
    add(at(2026, 3, 1, 22, 30), at(2026, 3, 2, 6)); // the phone's idea of the same night
    add(at(2026, 3, 2, 1), at(2026, 3, 2, 2)); // inside another one
    add(at(2026, 3, 2, 14), at(2026, 3, 2, 14, 45)); // a nap
    add(at(2026, 3, 3, 0, 30), at(2026, 3, 3, 7)); // after midnight
    add(at(2026, 3, 3, 23), at(2026, 3, 4, 6)); // woke up today
    const auto sets = read(records).dataSets();
    SAME(sets.size(), 1u);
    SAME(sets[0].reading.name, "Sleep");
    SAME(sets[0].reading.unit, "hours");
    CHECK(sets[0].reading.kind == Kind::Number);
    SAME(sets[0].records.size(), 2u);
    SAME(sets[0].records[0].when.toString(), "2026-03-02");
    SAME(sets[0].records[0].text, "9.25"); // 22:30 to 7:00, and the nap
    SAME(sets[0].records[1].text, "6.5");
}

void steps()
{
    HealthRecords records;
    records.today = *Day::from(2026, 3, 4);
    records.steps = {{*Day::from(2026, 3, 1), 1}, {*Day::from(2026, 3, 2), 20260105.4}, {*Day::from(2026, 3, 4), 12}};
    records.moods = {{{at(2026, 3, 2, 12), 0}, 0.5, true}};
    const auto draft = read(records);
    CHECK(draft.dateColumnIsKnown());
    const auto sets = draft.dataSets();
    SAME(sets.size(), 2u);
    SAME(sets[0].reading.name, "Mood");
    SAME(sets[1].reading.name, "Steps");
    CHECK(sets[1].reading.kind == Kind::Number);
    SAME(sets[1].records.size(), 2u); // today is not over
    SAME(sets[1].records[1].text, "20260105");
}

void nothing()
{
    FileError error;
    readHealth({}, healthRecipe(), error);
    SAME(error.title, "Apple Health gave the app no records");
}
}

int main()
{
    moods();
    sleep();
    steps();
    nothing();
    return report();
}
