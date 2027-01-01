// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "memory.h"

#include "check.h"
#include "helpers.h"
#include "project.h"

using namespace basset;

namespace {
Memory sleptWell()
{
    Memory memory{"m", "I slept well", Day(100), Day(119)};
    memory.about = "sleep";
    return memory;
}

DailyValues moods(int days)
{
    DailyValues values;
    for (int day = 90; day < 90 + days; ++day)
        values[Day(day)] = day % 3;
    return values;
}

void whatIsSavedComesBack()
{
    Memory memory = sleptWell();
    memory.shown = false;
    // What a newer app could have said about it stays there.
    memory.others = *Json::read(R"({"color":"red","fromMemory":{"sure":3}})");
    memory.otherUse = *Json::read(R"({"height":2})");
    const Json facts = factsOf(memory);
    CHECK(isMemory(facts));
    SAME(facts["kind"].toText(), "note"); // for apps that don't know about memory
    SAME(facts["color"].toText(), "red");
    SAME(facts["fromMemory"]["sure"].write(), "3");
    Memory again;
    readFacts(again, facts);
    readUse(again, useOf(memory));
    SAME(again.about, "sleep");
    CHECK(!again.shown);
    SAME(factsOf(again).write(), facts.write());
    SAME(useOf(again).write(), useOf(memory).write());

    // One without anything special is still marked, and shows.
    Memory plain;
    CHECK(isMemory(factsOf(plain)));
    readUse(plain, Json::object());
    CHECK(plain.shown);
    SAME(useOf(plain).write(), "{}");
}

void aDataSetIsNeverFromMemory()
{
    DataSet set;
    set.reading.kind = Kind::Note;
    CHECK(!isMemory(factsOf(set)));
    CHECK(!isMemory(Json()));
}

void otherDaysAreNothingSaid()
{
    const MemoryMatch match = matchMemory(moods(40), sleptWell(), {}, Day(95), Day(124));
    SAME(match.inside, 20);
    SAME(match.others, 10);
    SAME(match.recorded, 0);
    SAME(match.pairs.size(), size_t(30));
    CHECK(isEnough(match));
    // Days without a mood are in neither.
    DailyValues few = moods(40);
    few.erase(Day(100));
    few.erase(Day(97));
    const MemoryMatch less = matchMemory(few, sleptWell(), {}, Day(95), Day(124));
    SAME(less.inside, 19);
    SAME(less.others, 9);
    CHECK(!isEnough(less)); // 28 days together
}

void recordsAreUsedInstead()
{
    const MemoryMatch match = matchMemory(moods(40), sleptWell(), {Day(99), Day(100), Day(101), Day(300)}, Day(90), Day(129));
    SAME(match.inside, 18);
    SAME(match.others, 19);
    SAME(match.recorded, 3);
    for (const Pair &pair : match.pairs)
        CHECK(pair.day < Day(99) || Day(101) < pair.day);
}

void bothSidesNeedDays()
{
    Memory memory = sleptWell();
    memory.last = Day(103);
    CHECK(!isEnough(matchMemory(moods(40), memory, {}, Day(90), Day(129)))); // 4 days
    memory.last = Day(104);
    CHECK(isEnough(matchMemory(moods(40), memory, {}, Day(90), Day(129))));
    memory.first = Day(0);
    memory.last = Day(500);
    CHECK(!isEnough(matchMemory(moods(40), memory, {}, Day(90), Day(129)))); // no other days
}

void everyDayOfASpanHasARecord()
{
    DataSet set;
    set.records = {{{Day(5), 60}, "1"}, {{Day(5), 90}, "2"}, {{Day(9)}, "0"}};
    CHECK((daysWithRecords(set, Day(20)) == std::set<Day>{Day(5), Day(9)}));
    set.reading.kind = Kind::YesNo;
    set.reading.entry = Entry::Span;
    set.records = {{{Day(5)}, Day(7).toString()}};
    CHECK((daysWithRecords(set, Day(20)) == std::set<Day>{Day(5), Day(6), Day(7)}));

    // A project with a recipe of its own has records on the days that it shows.
    DataSet own = set;
    own.reading.kind = Kind::Number;
    own.workedOut = std::vector<Record>(1);
    own.workedOut->front().when.day = Day(8);
    CHECK((daysWithRecords(own, Day(20)) == std::set<Day>{Day(8)}));
}
}

int main()
{
    whatIsSavedComesBack();
    aDataSetIsNeverFromMemory();
    otherDaysAreNothingSaid();
    recordsAreUsedInstead();
    bothSidesNeedDays();
    everyDayOfASpanHasARecord();
    return report();
}
