// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Understanding dates and times, and finding them in a file.

#include "helpers.h"
#include "dates.h"

using namespace basset;

static void dates()
{
    const struct { const char *text, *expected; } cases[] = {
        {"2026-05-06", "2026-05-06"},
        {"2026/5/6", "2026-05-06"},
        {"2026-05-06T09:30", "2026-05-06T09:30:00.000"},
        {"2026-05-06 21:30:15", "2026-05-06T21:30:15.000"},
        {"2026-05-06T23:30:00-06:00", "2026-05-06T23:30:00.000"},
        {"2026-05-06T23:30:00+0530", "2026-05-06T23:30:00.000"},
        {"2026-05-06T01:30:00Z", "2026-05-05T20:30:00.000"},
        {"2026-05-06 01:30 UTC", "2026-05-05T20:30:00.000"},
        {"2026-05-06T09:30:00.123456", "2026-05-06T09:30:00.123"},
        {"5/6/2026", "2026-05-06"},
        {"5/6/26", "2026-05-06"},
        {"5/6/2026 9:30 PM", "2026-05-06T21:30:00.000"},
        {"5/6/2026, 12:05 am", "2026-05-06T00:05:00.000"},
        {"6.5.2026", "2026-05-06"},
        {"May 6, 2026", "2026-05-06"},
        {"May 6, 2026 at 9:30 p.m.", "2026-05-06T21:30:00.000"},
        {"Wednesday, May 6th, 2026", "2026-05-06"},
        {"Wed, 6 May 2026 08:00:00 +0000", "2026-05-06T08:00:00.000"},
        {"6 September 2026", "2026-09-06"},
        {"06-May-2026", "2026-05-06"},
        {"2024-02-29", "2024-02-29"},
        {"yesterday", ""}, {"20260506", ""}, {"May 6", ""}, {"Foo 6, 2026", ""},
        {"2026-05-06 or so", ""}, {"2026-05", ""}, {"", ""}, {"5", ""}, {"7.5", ""},
    };
    const ZoneOffset zone = [](std::int64_t) { return -300; };
    for (const auto &[text, expected] : cases) {
        const auto reading = readWhen(text, DateOrder::MonthFirst, zone);
        SAME(reading.result == WhenReading::Read ? reading.when.toString() : "", expected);
        if (!*expected)
            CHECK(reading.result == WhenReading::Unreadable);
    }
    for (const auto text : {"2026-02-30", "2023-02-29", "Feb 30, 2026", "13/13/2026", "2026-05-06 25:00",
                            "5/6/2026 13:00 PM"})
        CHECK(readWhen(text, DateOrder::MonthFirst).result == WhenReading::NotARealDate);

    // Every day of 800 years turns into a date and back.
    const int first = Day::from(1600, 1, 1)->number();
    int wrong = 0;
    for (int i = 0; i < 2 * 146097; ++i) {
        const Day day(first + i);
        wrong += Day::from(day.year(), day.month(), day.dayOfMonth()) != day;
    }
    SAME(wrong, 0);
    SAME(Day(0).toString(), "1970-01-01");
    SAME(Day(-1).toString(), "1969-12-31");
}

static void dateOrder()
{
    auto draft = readFile("Date,Mood\n03/04/2026,5\n25/04/2026,6\n");
    CHECK(draft.dateOrder() == DateOrder::DayFirst);
    SAME(draft.exampleDate(), "");
    SAME(draft.dataSets()[0].records[0].when.toString(), "2026-04-03");

    draft = readFile("Date,Mood\n03/03/2026,4\n03/04/2026,5\n05/04/2026,6\n");
    CHECK(!draft.dateOrder());
    SAME(draft.exampleDate(), "03/04/2026");
    draft.setDateOrder(DateOrder::DayFirst);
    SAME(draft.dataSets()[0].records[1].when.toString(), "2026-04-03");

    // One date that goes against the rest is a mistake in that row.
    const auto problems = readFile("Date,Mood\n25/04/2026,6\n26/04/2026,6\n04/27/2026,6\n").check();
    SAME(problems.size(), 1u);
    SAME(problems[0].line, 4);
}

static void dateColumns()
{
    const auto one = readFile("Name,Day,Score\nA,2026-01-01,1\nB,2026-01-02,2\n");
    CHECK(one.dateColumnIsKnown());
    SAME(one.dateColumns().size(), 1u);
    SAME(one.dateColumn(), 1u);

    auto two = readFile("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6,2026-02-02\n");
    CHECK(!two.dateColumnIsKnown());
    SAME(two.dateColumns().size(), 2u);
    two.setDateColumn(2);
    CHECK(two.dateColumnIsKnown());
    SAME(two.dataSets().back().records[0].when.toString(), "2026-02-01");

    // Dates that are mostly missing can't date the records, but one gap is worth
    // asking about.
    CHECK(readFile("Date,Paid\n2026-01-01,\n2026-01-02,\n2026-01-03,2026-02-01\n").dateColumnIsKnown());
    CHECK(!readFile("Date,Paid\n2026-01-01,\n2026-01-02,2026-02-01\n2026-01-03,2026-02-01\n")
               .dateColumnIsKnown());

    // A second date column that starts late in a long file is noticed too.
    std::string late = "Date,Paid\n";
    for (int i = 0; i < 2000; ++i)
        late += "2026-01-01," + std::string(i < 900 ? "" : "2026-02-01") + '\n';
    CHECK(!readFile(late).dateColumnIsKnown());
}

int main()
{
    dates();
    dateOrder();
    dateColumns();
    return report();
}
