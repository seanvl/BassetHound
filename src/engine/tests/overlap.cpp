// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Recognizing data that a project already has.

#include "helpers.h"
#include "overlap.h"
#include "wholeproject.h"

using namespace basset;
using namespace std::string_literals;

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
    const auto fresh = more.records(1, false);
    SAME(texts(joined(numbers, fresh, more.readings[1], Join::KeepOld).records), "01=7 02=8 03=5 04=6 ");
    SAME(texts(joined(numbers, fresh, more.readings[1], Join::UseNew).records), "01=7 02=8.5 03=5 04=6 ");

    // A value that was replaced is kept, also in the project's file and after another one.
    CHECK(joined(numbers, fresh, more.readings[1], Join::KeepOld).replaced.empty());
    Project project{"p", "P", "", "", {joined(numbers, fresh, more.readings[1], Join::UseNew)}, {}};
    project.dataSets[0].id = "d";
    addTo(project.dataSets[0], {Record{When{Day(20455)}, "9"}}, more.readings[1], Join::UseNew);
    const auto saved = readProject(writeProject(project));
    CHECK(saved.has_value());
    SAME(texts(saved->dataSets[0].records), "01=7 02=9 03=5 04=6 ");
    SAME(texts(saved->dataSets[0].replaced), "02=8 02=8.5 ");

    // Several notes on one day are paired by what they say.
    auto notes = readFile("Date,Note\n2026-01-01,walk\n2026-01-01,tea\n2026-01-01,tea\n2026-01-02,run\n")
                     .dataSets()[0];
    notes.reading.kind = Kind::Note;
    const auto file = readFile("Date,Note\n2026-01-01,tea\n2026-01-01,tea\n2026-01-01,walk\n"
                               "2026-01-01,call\n2026-01-02,run far\n");
    const auto events = file.records(1, true);
    const Overlap overlap = compare(notes, events, file.readings[1]);
    SAME(overlap.same, 3);
    SAME(overlap.added, 1);
    SAME(overlap.changed, 1);
    SAME(texts(joined(notes, events, file.readings[1], Join::UseNew).records), "01=tea 01=tea 01=walk 01=call 02=run far ");
    SAME(joined(notes, events, file.readings[1], Join::KeepOld).records.back().text, "run");
}

int main()
{
    overlaps();
    joining();
    return report();
}
