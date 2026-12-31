// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Reading a file as a whole, and what is said when something in it is wrong.

#include "helpers.h"
#include "column.h"
#include "overlap.h"
#include "text.h"

#include <chrono>

using namespace basset;
using namespace std::string_literals;

static void values()
{
    const struct { const char *text; bool comma; double expected; } cases[] = {
        {"7.5", false, 7.5}, {"-0.25", false, -0.25}, {"+3", false, 3}, {".5", false, .5},
        {"\u22123", false, -3}, {"1,234,567.5", false, 1234567.5}, {"-1,234", false, -1234},
        {"12,34", false, -999}, {"1,2345", false, -999}, {"1e3", false, 1000}, {"7,5", true, 7.5},
        {"1.234,5", true, 1234.5}, {"7.5", true, 7.5}, {"n/a", false, -999}, {"nan", false, -999},
        {"inf", false, -999}, {"1e999", false, -999}, {"0x10", false, -999}, {"1e", false, -999},
        {".", false, -999}, {"5 kg", false, -999},
    };
    for (const auto &[text, comma, expected] : cases) {
        Reading reading;
        reading.decimalComma = comma;
        SAME(reading.number(text).value_or(-999), expected);
    }
    Reading mood;
    mood.low = 1;
    mood.high = 10;
    SAME(*mood.mood("1"), -1.0);
    SAME(*mood.mood("5.5"), 0.0);
    SAME(*mood.mood("10"), 1.0);
    CHECK(!mood.mood("11"));
    for (int level = -3; level <= 3; ++level)
        SAME(moodLevel(*mood.mood(moodLevelName(level))), level);
}

static void guesses()
{
    const auto draft = readFile("Date,Mood,Weight (kg),win,room,Comment,steps,feeling,Blank\n"
                                "2026-01-01,5,70.1,y,Front,one,100,Pleasant,\n"
                                "2026-01-02,6,70.2,n,Back,two,200,Neutral,\n"
                                "2026-01-03,7,70.3,n,Front,three,300,,\n"
                                "2026-01-04,8,70.4,y,Back,,400,Very Pleasant,\n");
    SAME(draft.dateColumn(), 0u);
    const Kind kinds[] = {Kind::Mood, Kind::Number, Kind::YesNo, Kind::Category, Kind::Note,
                          Kind::Number, Kind::Mood, Kind::LeaveOut};
    for (std::size_t i = 0; i < std::size(kinds); ++i)
        SAME(int(draft.readings[i + 1].kind), int(kinds[i]));
    SAME(draft.readings[1].low, 1.0);
    SAME(draft.readings[1].high, 10.0);
    SAME(draft.readings[2].name, "Weight");
    SAME(draft.readings[2].unit, "kg");
    CHECK(draft.readings[6].combine == Combine::Total);
    CHECK(draft.check().empty());
    SAME(draft.dataSets().size(), 7u);

    // The columns that hold the time of day and the same name twice.
    const auto timed = readFile("Date,Time,Mood,mood\n2026-01-01,9:00 PM,4,1\n2026-01-01,8:00 AM,8,2\n"
                                "2026-01-02,,6,3\n");
    SAME(timed.timeColumn(), 1u);
    SAME(timed.columnNames()[3], "mood 2");
    const auto sets = timed.dataSets();
    SAME(sets[0].records[0].when.toString(), "2026-01-01T08:00:00.000"); // sorted by time
    SAME(sets[0].records[2].when.toString(), "2026-01-02");
}

static void combining()
{
    auto draft = readFile("Date,Value\n2026-01-01 08:00,2\n2026-01-01 20:00,6\n2026-01-03 09:00,5\n");
    const auto firstDay = [&](Combine combine) {
        draft.readings[1].combine = combine;
        const auto set = draft.dataSets()[0];
        const auto days = daily(set.records, set.reading);
        SAME(days.size(), 2u);
        return days.begin()->second;
    };
    SAME(firstDay(Combine::Average), 4.0);
    SAME(firstDay(Combine::Total), 8.0);
    SAME(firstDay(Combine::First), 2.0);
    SAME(firstDay(Combine::Last), 6.0);
    SAME(firstDay(Combine::Highest), 6.0);
    SAME(firstDay(Combine::Lowest), 2.0);
}

static void badFiles()
{
    const struct { std::string bytes; const char *says; } cases[] = {
        {"  \n", "empty"},
        {"Date,Mood\n", "no records"},
        {"2026-01-01,5\n2026-01-02,6\n", "not column names"},
        {"Name,Mood\nA,5\nB,6\n", "holds dates"},
        {"Date\n2026-01-01\n", "nothing else"},
        {"Date,Note\n2026-01-01,\"oops\n2026-01-02,a\n", "Line 2 has a quotation mark"},
        {"PK\x03\x04zip", "spreadsheet"},
        {"%PDF-1.7", "PDF"},
        {"[{\"a\": 1}]", "JSON"},
        {"a\0b,c"s, "not a text file"},
    };
    for (const auto &[bytes, says] : cases) {
        FileError error;
        ImportDraft::read(bytes, error);
        CHECK(error.title.find(says) != std::string::npos);
        CHECK(!error.fix.empty());
    }
}

static void badRows()
{
    const auto problems = readFile("Date,Steps,Walk\n"
                                   "2026-01-01,100,yes\n"
                                   ",100,yes\n"            // 3: no date
                                   "2026-02-30,100,yes\n"  // 4: not a real date
                                   "soon,100,yes\n"        // 5: unreadable
                                   "2026-01-05,100\n"      // 6: too few
                                   "2026-01-06,1,yes,no\n" // 7: too many
                                   "2026-01-07,lots,yes\n" // 8: not a number
                                   "2026-01-08,8,maybe\n"  // 9: not yes or no
                                   "2026-01-01,200,yes\n"  // 10: conflicts with line 2
                                   "2026-01-01,100,yes\n"  // the same again is fine
                                   "2026-01-12,,\n").check(); // blanks are gaps
    SAME(problems.size(), 8u);
    for (std::size_t i = 0; i < problems.size(); ++i) {
        SAME(problems[i].line, int(i) + 3);
        SAME(problems[i].aboutValue, i >= 5);
        CHECK(!problems[i].fix.empty());
        CHECK(problems[i].title.find("lots") == std::string::npos); // titles go in the log
    }
}

static void samples()
{
    SAME(readFile(sample("mood-and-sleep.csv")).check().size(), 0u);
    SAME(readFile(sample("house-log.csv")).check().size(), 0u);
    SAME(readFile(sample("two-dates.csv")).check().size(), 0u);
    SAME(readFile(sample("two-dates.csv")).dateColumns().size(), 2u);
    CHECK(!readFile(sample("unclear-dates.csv")).dateOrder());
    const auto problems = readFile(sample("mood-with-mistakes.csv")).check();
    SAME(problems.size(), 3u);
    SAME(problems[0].title, "Line 14 has no date");
}

static void largeFile()
{
    std::string bytes = "Date,Mood,Value\n";
    for (int i = 0; i < 100000; ++i) {
        const When when{Day(18262 + i / 144), i % 144 * 600000};
        bytes += when.toString() + ',' + std::to_string(i % 10 + 1) + ',' + std::to_string(i) + ".5\n";
    }
    const auto start = std::chrono::steady_clock::now();
    const auto draft = readFile(bytes);
    CHECK(draft.check().empty());
    const auto sets = draft.dataSets();
    CHECK(findMatches(draft, sets)[2]->overlap.nothingNew());
    SAME(daily(sets[1].records, sets[1].reading).size(), 695u);
    const std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
    std::cout << "100,000 rows took " << taken.count() << " s\n";
    CHECK(taken.count() < 5);
}

int main()
{
    values();
    guesses();
    combining();
    badFiles();
    badRows();
    samples();
    largeFile();
    return report();
}
