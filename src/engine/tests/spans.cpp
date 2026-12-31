// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "spans.h"

#include "check.h"
#include "entries.h"
#include "medication.h"
#include "yesno.h"
#include "wholeproject.h"

using namespace basset;

namespace {
Record span(int first, std::optional<int> last)
{
    return {{Day(first)}, spanText(last ? std::optional(Day(*last)) : std::nullopt)};
}

void days()
{
    const std::vector<Record> trips{span(10, 12), span(20, {})};
    const DailyValues values = spanDays(trips, Day(9), Day(22));
    SAME(values.size(), 14u);
    SAME(values.at(Day(9)), 0);
    SAME(values.at(Day(10)), 1);
    SAME(values.at(Day(12)), 1);
    SAME(values.at(Day(13)), 0);
    SAME(values.at(Day(22)), 1);
    // Only what is asked for.
    SAME(spanDays(trips, Day(11), Day(11)).size(), 1u);
    CHECK(!spanEnd(span(5, 4), Day(9)));
}

void saved()
{
    Project project;
    DataSet set;
    set.id = "t";
    set.reading.name = "Trip";
    set.reading.kind = Kind::YesNo;
    set.reading.entry = Entry::Span;
    set.records = {span(10, 12), span(20, {})};
    project.id = "p";
    project.dataSets = {set};
    const auto read = readProject(writeProject(project));
    CHECK(read.has_value());
    CHECK(holdsSpans(read->dataSets[0]));
    SAME(read->dataSets[0].records[1].text, "still going");
    CHECK(!detailOf(set));
    // It says nothing about how a day was, so the chart can't open on it.
    CHECK(project.mainMeasure() == nullptr);
    SAME(project.recordedDays()->last.number(), 20);
    project.dataSets[0].records.pop_back();
    SAME(project.recordedDays()->last.number(), 12);
}

void countedDoses()
{
    DataSet set;
    set.reading.name = "Stretching";
    set.reading.kind = Kind::Medication;
    set.source = "Apple Health";
    set.records = {{{Day(1), 1000}, "20 mg"}, {{Day(1), 2000}, "taken"}, {{Day(2), 1000}, "skipped"}, {{Day(3), 1}, "2 doses"}};
    countDoses(set);
    DataSet mine;
    mine.records = {{{Day(3), 5}, "1"}, {{Day(4)}, "yes"}, {{Day(5)}, "no"}};
    mine.replaced = {{{Day(9)}, "1"}};
    addLogged(set, mine);
    const DailyValues days = daily(set.records, set.reading);
    SAME(days.at(Day(1)), 2);
    SAME(days.at(Day(2)), 0);
    SAME(days.at(Day(3)), 2);
    SAME(days.at(Day(4)), 1);
    SAME(days.at(Day(5)), 0);
    SAME(set.records[0].text, "20 mg");
    CHECK(set.records[4].here && !set.records[0].here);
    SAME(set.replaced.size(), 1u);
    SAME(settled(set.reading, set.records).from.value_or(0), 1);

    CHECK(cameAsMedication(set));
    makeMedication(set);
    const Course course = courseOf(set.records, set.reading);
    SAME(course.days.at(Day(1)).taken, 2);
    SAME(course.days.at(Day(2)).skipped, 1);
    SAME(course.days.at(Day(3)).taken, 2);
}
}

int main()
{
    days();
    saved();
    countedDoses();
    return report();
}
