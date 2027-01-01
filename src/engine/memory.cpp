// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "memory.h"

#include "project.h"
#include "spans.h"

namespace basset {
namespace {
constexpr int FewestOnEachSide = 5;
constexpr int FewestTogether = 30; // as in link.cpp

// These words are part of what is saved. Add to them, but never change them.
constexpr const char *Name = "fromMemory";
const std::vector<std::string_view> FactNames{Name, "kind", "combine"};
const std::vector<std::string_view> MemoryNames{"about"};
const std::vector<std::string_view> UseNames{"hidden"};
}

Json factsOf(const Memory &memory)
{
    Json said = Json::object();
    if (!memory.about.empty())
        said.set("about", memory.about);
    said.addMissing(memory.others[Name]);
    Json json = Json::object();
    json.set("kind", "note");
    json.set("combine", "last");
    json.set(Name, std::move(said));
    json.addMissing(memory.others.except({Name}));
    return json;
}

bool isMemory(const Json &facts)
{
    return facts[Name].type() == Json::Object;
}

void readFacts(Memory &memory, const Json &facts)
{
    memory.about = facts[Name]["about"].toText();
    memory.others = facts.except(FactNames);
    if (const Json rest = facts[Name].except(MemoryNames); !rest.items().empty()) {
        if (memory.others.type() != Json::Object)
            memory.others = Json::object();
        memory.others.set(Name, rest);
    }
}

Json useOf(const Memory &memory)
{
    Json json = Json::object();
    if (!memory.shown)
        json.set("hidden", true);
    json.addMissing(memory.otherUse);
    return json;
}

void readUse(Memory &memory, const Json &use)
{
    memory.shown = !use["hidden"].toBool();
    memory.otherUse = use.except(UseNames);
}

std::set<Day> daysWithRecords(const DataSet &set, Day until)
{
    std::set<Day> days;
    for (const Record &record : set.records) {
        const Day last = holdsSpans(set) ? spanEnd(record, until).value_or(record.when.day) : record.when.day;
        for (int day = record.when.day.number(); day <= last.number(); ++day)
            days.insert(Day(day));
    }
    return days;
}

MemoryMatch matchMemory(const DailyValues &measure, const Memory &memory, const std::set<Day> &recorded,
                        Day from, Day to)
{
    MemoryMatch match;
    for (const auto &[day, value] : measure) {
        if (day < from || to < day)
            continue;
        if (recorded.count(day)) {
            ++match.recorded;
            continue;
        }
        const bool isInside = memory.covers(day);
        ++(isInside ? match.inside : match.others);
        match.pairs.push_back({day, value, isInside ? 1.0 : 0.0});
    }
    return match;
}

bool isEnough(const MemoryMatch &match)
{
    return match.inside >= FewestOnEachSide && match.others >= FewestOnEachSide
        && match.inside + match.others >= FewestTogether;
}

}
