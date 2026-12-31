// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "check.h"
#include "importer.h"
#include "json.h"
#include "library.h"
#include "overlap.h"
#include "text.h"

#include <chrono>
#include <fstream>
#include <iterator>

using namespace basset;
using namespace std::string_literals;

static ImportDraft readFile(std::string_view bytes)
{
    FileError error;
    auto draft = ImportDraft::read(bytes, error);
    SAME(error.title, "");
    return draft;
}

static std::string sample(const std::string &name)
{
    std::ifstream file(SAMPLES + name, std::ios::binary);
    CHECK(file.good());
    return {std::istreambuf_iterator<char>(file), {}};
}

static void csv()
{
    const auto table = readCsv("Date,Note\r\n2026-01-01,\"a, \"\"b\"\"\nsecond line\"\r\n\r\n2026-01-02, c \n,\n");
    SAME(table.names.size(), 2u);
    SAME(table.rows.size(), 2u); // blank lines and rows without anything are left out
    SAME(table.rows[0].cells[1], "a, \"b\"\nsecond line");
    SAME(table.rows[0].line, 2);
    SAME(table.rows[1].line, 5);
    SAME(table.rows[1].cells[1], "c");
    for (const auto text : {"a,b\n1,2", "a;b\n1;2", "a\tb\n1\t2", "a|b\n1|2", "\"a,,,\";b\n1;2"}) {
        const auto split = readCsv(text);
        SAME(split.names.size(), 2u);
        SAME(split.rows[0].cells[1], "2");
    }
}

static void text()
{
    SAME(decoded("caf\u00e9"), "caf\u00e9");
    SAME(decoded("\xef\xbb\xbf" "caf\u00e9"), "caf\u00e9");
    SAME(decoded("caf\xe9"), "caf\u00e9"); // Latin-1
    SAME(decoded("\xff\xfe" "a\0\xe9\0"s), "a\u00e9");
    SAME(decoded("\xfe\xff\0a\xd8\x3d\xde\x00"s), "a\U0001F600");
    SAME(shortened("caf\u00e9", 4), "caf\u2026"); // never half a letter
    SAME(simplified("  a \n b "), "a b");
}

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

static void json()
{
    const auto read = Json::read(R"( {"a": [1, -2.5e1, true, null], "b\n": "\u00e9\ud83d\ude00\"" , "c": {}} )");
    CHECK(read.has_value());
    SAME((*read)["a"].at(1).toNumber(), -25.0);
    SAME((*read)["b\n"].toText(), "\u00e9\U0001F600\"");
    SAME(Json::read(read->write())->write(), read->write());
    SAME(Json(0.1).write(), "0.10000000000000001");
    for (const auto text : {"", "{", "[1,]", "{\"a\"}", "\"open", "1 2", "nul", "\"\\x\"", "{1:2}"})
        CHECK(!Json::read(text));
    CHECK(!Json::read(std::string(100000, '['))); // never runs out of stack
}

static void projects()
{
    Project project{"p1", "Caf\u00e9 \"one\"", "d1", "2026-01-01T00:00:00",
                    readFile("Date,Mood,Note\n2026-01-01 08:00,5,\"a, b\nc\"\n2026-01-02,,d\n").dataSets(), {}, {}, false, {}};
    project.dataSets[0].id = "d1";
    project.dataSets[1].id = "d2";
    project.dataSets[1].source = "x.csv";
    project.city = City{"Oslo, Norway", {59.91, 10.75}};
    project.layers = {Layer::Rain, Layer::Daylight};
    project.mayAskNasa = true;
    project.weather = {Weather{{59.9, 10.8}, {Day(20454), Day(20456)}, Day(20460), "v2.8",
                              {{Layer::Rain, {{Day(20454), 0.1}, {Day(20456), 7.25}}}, {Layer::Cloud, {}}}}};
    const auto loaded = Project::read(project.write());
    CHECK(loaded.has_value());
    SAME(loaded->write(), project.write());
    SAME(loaded->name, project.name);
    SAME(loaded->city->place.latitude, 59.91);
    CHECK(loaded->layers == project.layers);
    CHECK(loaded->weather[0].figures == project.weather[0].figures); // the missing day stays missing
    SAME(loaded->weather[0].asked.number(), 20460);
    SAME(loaded->recordedDays()->first.toString(), "2026-01-01");
    SAME(loaded->recordedDays()->last.toString(), "2026-01-02");
    // A file from before there were cities and layers.
    const auto older = Project::read(R"({"format": 1, "id": "x", "dataSets": []})");
    CHECK(older && !older->city && older->layers.empty() && !older->recordedDays());
    SAME(loaded->mainMeasure()->id, "d1");
    // Without a choice, mood comes before what was there first.
    Project several{"p2", "Several", "gone", "", readFile("Date,Sleep,Mood\n2026-01-01,7,5\n").dataSets(),
                    {}, {}, false, {}};
    SAME(several.mainMeasure()->reading.name, "Mood");
    SAME(loaded->dataSets[1].records[0].text, "a, b\nc");
    SAME(loaded->dataSets[0].records[0].when.toString(), "2026-01-01T08:00:00.000");
    CHECK(!Project::read(project.write().substr(0, 100))); // cut short
    CHECK(!Project::read(R"({"format": 99, "id": "x"})")); // from a newer app
}

// Saving never drops the weather and layers of a newer app.
static void newerWeather()
{
    const auto file = [](const std::string &layers, const std::string &weather) {
        return R"({"format":1,"id":"p","layers":)" + layers + R"(,"mayAskNasa":true,"weather":)" + weather + '}';
    };
    const std::string newer = R"([{"latitude":59.5,"longitude":10.5,"first":"2026-01-02","last":"2026-01-03",)"
        R"("asked":"2026-01-05","version":"v2","figures":{"temperature":[1.5,null],"wind":[null,{"gust":8}]},)"
        R"("hours":[1,2]},{"latitude":60.5,"longitude":5.5,"first":"2026-01-02","last":"2026-01-02",)"
        R"("asked":"2026-01-05","version":"v2","figures":{"rain":[4]}}])";
    auto project = Project::read(file(R"(["moonlight","rain",{"new":1},"daylight"])", newer));
    CHECK(project.has_value());
    const auto saved = [&](const char *name) { return (*Json::read(project->write()))[name].write(); };
    SAME(saved("weather"), newer);
    SAME(saved("layers"), R"(["moonlight","rain",{"new":1},"daylight"])");
    project->layers = {Layer::Daylight, Layer::Snow};
    SAME(saved("layers"), R"(["moonlight",{"new":1},"daylight","snow"])");

    // More days before the first one: each figure stays with its own day.
    addWeather(project->weather, {{59.5, 10.5}, {*Day::from(2026, 1, 1), *Day::from(2026, 1, 2)},
                                  *Day::from(2026, 1, 6), "v3", {{Layer::Temperature, {{*Day::from(2026, 1, 1), 9}}}}});
    SAME(project->weather.size(), std::size_t(2)); // the other place is still there
    const auto grown = *Json::read(project->write());
    SAME(grown["weather"].at(0)["figures"].write(),
         R"({"temperature":[9,1.5,null],"wind":[null,null,{"gust":8}]})");
    SAME(grown["weather"].at(0)["hours"].write(), "[1,2]");

    // With something this app can't keep, the file is left alone.
    const std::string start = R"([{"first":"2026-01-02","last":"2026-01-03","asked":"2026-01-05","figures":)";
    CHECK(Project::read(file("[]", start + R"({"rain":[1,2]}}])")).has_value());
    CHECK(Project::read(file("[]", start.substr(1) + R"({"rain":[1,2]}})"))->weather.size() == 1); // as first saved
    for (const std::string figures : {R"({"rain":[1,2,3]})", R"({"rain":[1,"wet"]})", R"({"wind":{"a":1}})"})
        CHECK(!Project::read(file("[]", start + figures + "}]")));
    CHECK(!Project::read(file("[]", R"([{"first":"?"}])")));
    CHECK(!Project::read(file("[]", R"({"days":[]})")));
}

// A project that holds what is in `first`, and what importing `second` would do.
static std::vector<std::optional<Match>> matchesFor(const std::string &first, const std::string &second)
{
    return findMatches(readFile(second), readFile(first).dataSets());
}

static void overlaps()
{
    const std::string file = "Date,Sleep,Tea\n2026-01-01,7,1\n2026-01-02,8,2\n2026-01-03,6,3\n"
                             "2026-01-04,5,4\n2026-01-05,9,1\n2026-01-06,7,2\n2026-01-07,8,3\n";
    const std::string rows = file.substr(file.find('\n'));

    // The same file again, in any order, with other names or written another way.
    for (const std::string &again : {file, "Date,Rest,Cups"s + rows,
                                     "Date;Rest;Cups\n07.01.2026;8,0;3,0\n01.01.2026;7,0;1,0\n"
                                     "02.01.2026;8,0;2,0\n03.01.2026;6,0;3,0\n04.01.2026;5,0;4,0\n"
                                     "05.01.2026;9,0;1,0\n06.01.2026;7,0;2,0\n"s}) {
        auto draft = readFile(again);
        draft.setDateOrder(again[4] == ';' ? DateOrder::DayFirst : DateOrder::MonthFirst);
        const auto matches = findMatches(draft, readFile(file).dataSets());
        CHECK(!matches[0]); // the dates
        for (std::size_t i = 1; i < 3; ++i) {
            CHECK(matches[i] && matches[i]->overlap.nothingNew());
            SAME(matches[i]->set, i - 1);
            SAME(matches[i]->overlap.same, 7);
            CHECK(matches[i]->join == Join::KeepOld);
        }
    }

    // More records, with or without the old ones in the same file.
    auto match = matchesFor(file, "Date,Sleep\n2026-01-07,8\n2026-01-08,9\n")[1];
    CHECK(match && match->join == Join::KeepOld);
    SAME(match->overlap.same, 1);
    SAME(match->overlap.added, 1);
    match = matchesFor(file, "Date,sleep\n2026-02-01,8\n")[1];
    CHECK(match && match->join == Join::KeepOld && match->overlap.outside);
    // In between, nothing says that it is the same thing.
    match = matchesFor("Date,Sleep\n2026-01-01,7\n2026-01-03,7\n", "Date,Sleep\n2026-01-02,8\n")[1];
    CHECK(match && match->join == Join::Separate);

    // A corrected value has to be asked about. Mostly different values are
    // something else, and so is another unit.
    match = matchesFor(file, "Date,Sleep\n2026-01-01,7\n2026-01-02,8.5\n2026-01-08,9\n")[1];
    CHECK(match && match->join == Join::Ask);
    SAME(match->overlap.changed, 1);
    SAME(match->overlap.when.toString(), "2026-01-02");
    SAME(match->overlap.oldText, "8");
    SAME(match->overlap.newText, "8.5");
    match = matchesFor(file, "Date,Sleep\n2026-01-01,1\n2026-01-02,2\n2026-01-03,6\n")[1];
    CHECK(match && match->join == Join::Separate);
    CHECK(!matchesFor("Date,Weight (kg)\n2026-01-01,70\n", "Date,Weight (lb)\n2026-01-02,154\n")[1]);

    // Equal values under another name can be chance when there are few of them.
    CHECK(!matchesFor(file, "Date,Rest\n2026-01-01,7\n2026-01-02,8\n")[1]);
    CHECK(!matchesFor("Date,Tea"s + "\n2026-01-01,yes\n2026-01-02,yes\n2026-01-03,yes\n2026-01-04,yes\n"
                      "2026-01-05,yes\n2026-01-06,yes\n2026-01-07,yes\n",
                      "Date,Milk\n2026-01-01,yes\n2026-01-02,yes\n2026-01-03,yes\n2026-01-04,yes\n"
                      "2026-01-05,yes\n2026-01-06,yes\n2026-01-07,yes\n")[1]);

    // Values that the data set can't make sense of are not added to it.
    auto sets = readFile("Date,Score\n2026-01-01,7\n").dataSets();
    match = findMatches(readFile("Date,Score\n2026-01-01,7\n2026-01-02,good\n2026-01-03,bad\n"), sets)[1];
    CHECK(match && !match->overlap.fits && match->join == Join::Separate);

    // Two columns that are equal go with one data set each, by name.
    const std::string twins = "Date,A,B\n2026-01-01,1,1\n2026-01-02,2,2\n2026-01-03,1,1\n"
                              "2026-01-04,2,2\n2026-01-05,1,1\n2026-01-06,2,2\n";
    const auto both = matchesFor(twins, twins);
    SAME(both[1]->set, 0u);
    SAME(both[2]->set, 1u);
}

static DataSet joined(DataSet set, const std::vector<Record> &records, const Reading &reading, Join join)
{
    addTo(set, records, reading, join);
    return set;
}

static void joining()
{
    const auto texts = [](const std::vector<Record> &records) {
        std::string all;
        for (const Record &record : records)
            all += record.when.toString().substr(8) + '=' + record.text + ' ';
        return all;
    };
    const auto numbers = readFile("Date,Sleep\n2026-01-01,7\n2026-01-02,8\n2026-01-04,6\n").dataSets()[0];
    const auto more = readFile("Date,Sleep\n2026-01-02,8.5\n2026-01-03,5\n2026-01-04,6.0\n");
    const auto fresh = more.records(1, Kind::Number);
    SAME(texts(joined(numbers, fresh, more.readings[1], Join::KeepOld).records), "01=7 02=8 03=5 04=6 ");
    SAME(texts(joined(numbers, fresh, more.readings[1], Join::UseNew).records), "01=7 02=8.5 03=5 04=6 ");

    // A value that was replaced is kept, also in the project's file and after another one.
    CHECK(joined(numbers, fresh, more.readings[1], Join::KeepOld).replaced.empty());
    Project project{"p", "P", "", "", {joined(numbers, fresh, more.readings[1], Join::UseNew)}, {}};
    project.dataSets[0].id = "d";
    addTo(project.dataSets[0], {Record{When{Day(20455)}, "9"}}, more.readings[1], Join::UseNew);
    const auto saved = Project::read(project.write());
    CHECK(saved.has_value());
    SAME(texts(saved->dataSets[0].records), "01=7 02=9 03=5 04=6 ");
    SAME(texts(saved->dataSets[0].replaced), "02=8 02=8.5 ");

    // Several notes on one day are paired by what they say.
    auto notes = readFile("Date,Note\n2026-01-01,walk\n2026-01-01,tea\n2026-01-01,tea\n2026-01-02,run\n")
                     .dataSets()[0];
    notes.reading.kind = Kind::Note;
    const auto file = readFile("Date,Note\n2026-01-01,tea\n2026-01-01,tea\n2026-01-01,walk\n"
                               "2026-01-01,call\n2026-01-02,run far\n");
    const auto events = file.records(1, Kind::Note);
    const Overlap overlap = compare(notes, events, file.readings[1]);
    SAME(overlap.same, 3);
    SAME(overlap.added, 1);
    SAME(overlap.changed, 1);
    SAME(texts(joined(notes, events, file.readings[1], Join::UseNew).records), "01=tea 01=tea 01=walk 01=call 02=run far ");
    SAME(joined(notes, events, file.readings[1], Join::KeepOld).records.back().text, "run");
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

// Saving never drops what a newer app added to the file.
static void newerProjects()
{
    const std::string newer = R"({"format":1,"id":"p","name":"Old","description":"Mine","main":"d","created":"2026-01-01T00:00:00",)"
        R"("dataSets":[{"id":"d","name":"Mood","unit":"","kind":"mood","combine":"average","low":1,"high":7,)"
        R"("decimalComma":false,"source":"a.csv","records":[["2026-01-01","5"]],"recipe":"How I felt"}],)"
        R"("city":{"name":"Oslo","latitude":59.5,"longitude":10.5,"zone":"Europe/Oslo"},)"
        R"("layers":["moonlight","daylight","tides"],"mayAskNasa":false,"weather":[],"goal":"Rest","plan":{"days":[1,null,2.5]}})";
    auto project = Project::read(newer);
    CHECK(project.has_value());
    SAME(project->write(), newer);

    // What this app changes itself leaves the rest alone.
    project->name = "New";
    project->layers.clear();
    project->dataSets[0].reading.name = "Feeling";
    auto changed = Json::read(project->write());
    SAME((*changed)["name"].toText(), "New");
    SAME((*changed)["layers"].write(), R"(["moonlight","tides"])");
    SAME((*changed)["description"].toText(), "Mine");
    SAME((*changed)["goal"].toText(), "Rest");
    SAME((*changed)["plan"].write(), R"({"days":[1,null,2.5]})");
    SAME((*changed)["dataSets"].at(0)["name"].toText(), "Feeling");
    SAME((*changed)["dataSets"].at(0)["recipe"].toText(), "How I felt");
    SAME((*changed)["city"]["zone"].toText(), "Europe/Oslo");
    project->layers = {Layer::Daylight};
    SAME((*Json::read(project->write()))["layers"].write(), R"(["moonlight","daylight","tides"])");
    // Another city does not get what was said about the old one.
    project->city = City{"Bergen", {60.5, 5.5}};
    SAME((*Json::read(project->write()))["city"]["zone"].type(), Json::Null);

    // Everything this app writes is on its own lists of names.
    Project full{"p", "Full", "d1", "", readFile("Date,Mood\n2026-01-01,5\n").dataSets(),
                 City{"Oslo", {59.5, 10.5}}, {Layer::Daylight, Layer::Rain}, true,
                 {Weather{{59.5, 10.5}, {Day(1), Day(2)}, Day(3), "v2", {{Layer::Rain, {{Day(1), 4}}}}}}};
    full.dataSets[0].id = "d1";
    const auto own = Project::read(full.write());
    CHECK(own.has_value());
    SAME(own->others.items().size(), std::size_t(0));
    SAME(own->dataSets[0].others.items().size(), std::size_t(0));
    SAME(own->city->others.items().size(), std::size_t(0));
    SAME(own->weather[0].others.items().size(), std::size_t(0));
    SAME(own->weather[0].otherFigures.size(), std::size_t(0));

    // A record with more in it than this app can keep: the file is left alone.
    CHECK(!Project::read(R"({"format":1,"id":"p","dataSets":[{"id":"d","kind":"mood","combine":"average",)"
                         R"("records":[["2026-01-01","5","more"]]}]})"));
}

static void library()
{
    Library library;
    library.folders = {{"a", "Health", "", true}, {"b", "Sleep", "a", false}, {"c", "Naps", "b", true}};
    library.projects = {{"p", {"b", "2026-01-02T03:04:05Z", true}}, {"q", {"c", "", false}}};
    library.sort = "name";

    auto again = Library::read(library.write());
    CHECK(again);
    SAME(again->folders.size(), 3u);
    SAME(again->find("b")->name, "Sleep");
    SAME(again->find("b")->parent, "a");
    CHECK(!again->find("b")->open);
    SAME(again->projects["p"].folder, "b");
    SAME(again->projects["p"].opened, "2026-01-02T03:04:05Z");
    CHECK(again->projects["p"].favorite);
    CHECK(!again->projects["q"].favorite);
    SAME(again->sort, "name");

    CHECK(again->isWithin("c", "a"));
    CHECK(again->isWithin("a", "a"));
    CHECK(!again->isWithin("a", "c"));
    CHECK(!again->isWithin("", "a"));

    // What was in a deleted folder moves up one level.
    again->removeFolder("b");
    SAME(again->folders.size(), 2u);
    SAME(again->find("c")->parent, "a");
    SAME(again->projects["p"].folder, "a");
    SAME(again->projects["q"].folder, "c");
    again->removeFolder("a");
    SAME(again->projects["p"].folder, "");

    // Nothing gets lost when the file is wrong: circles and missing folders.
    library.folders = {{"a", "A", "b", true}, {"b", "B", "a", true}, {"c", "C", "gone", true}, {"d", "D", "d", true}};
    library.projects = {{"p", {"gone", "", false}}};
    again = Library::read(library.write());
    CHECK(again);
    int atTop = 0;
    for (const Folder &folder : again->folders)
        atTop += folder.parent.empty();
    SAME(atTop, 3); // one of the circle, and the last two
    SAME(again->projects["p"].folder, "");

    // Saving keeps what a newer app added, also after changes.
    const std::string newer = R"({"format":1,"sort":"size","folders":[)"
        R"({"id":"a","name":"A","in":"","open":true,"color":"red"}],)"
        R"("projects":[{"id":"p","in":"a","opened":"","favorite":true,"tags":["x",null]}],"views":{"n":1}})";
    again = Library::read(newer);
    CHECK(again);
    SAME(again->write(), newer);
    again->find("a")->name = "B";
    again->projects["p"].favorite = false;
    const auto changed = Json::read(again->write());
    SAME((*changed)["folders"].at(0)["color"].toText(), "red");
    SAME((*changed)["projects"].at(0)["tags"].write(), R"(["x",null])");
    SAME((*changed)["views"].write(), R"({"n":1})");

    CHECK(!Library::read("{\"format\": 2}"));
    CHECK(!Library::read("{\"format\": 1"));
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
    csv();
    text();
    dates();
    dateOrder();
    dateColumns();
    values();
    guesses();
    combining();
    json();
    projects();
    overlaps();
    joining();
    library();
    newerWeather();
    badFiles();
    badRows();
    samples();
    newerProjects();
    largeFile();
    return report();
}
