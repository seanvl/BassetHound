// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "entries.h"

#include "medication.h"
#include "spans.h"

#include "text.h"

#include <algorithm>
#include <cmath>

namespace basset {

static bool before(const Record &a, const Record &b)
{
    return a.when < b.when;
}

std::size_t addEntry(DataSet &set, Record record)
{
    const auto place = std::upper_bound(set.records.begin(), set.records.end(), record, before);
    const auto added = set.records.insert(place, std::move(record));
    return static_cast<std::size_t>(added - set.records.begin());
}

std::vector<std::size_t> entriesAt(const DataSet &set, const When &when)
{
    const auto [first, last] = std::equal_range(set.records.begin(), set.records.end(), Record{when, {}}, before);
    std::vector<std::size_t> places;
    for (auto it = first; it != last; ++it)
        places.push_back(static_cast<std::size_t>(it - set.records.begin()));
    return places;
}

std::size_t correctEntry(DataSet &set, std::size_t place, Record record)
{
    record.id = set.records[place].id;
    record.health = set.records[place].health;
    deleteEntry(set, place);
    return addEntry(set, std::move(record));
}

void deleteEntry(DataSet &set, std::size_t place)
{
    const auto it = set.records.begin() + static_cast<std::ptrdiff_t>(place);
    set.replaced.push_back(std::move(*it));
    set.replaced.back().id = 0;
    set.records.erase(it);
}

// Whether the scale has whole numbers, and few enough to pick one from.
static bool canPick(const Reading &reading)
{
    const double steps = reading.high - reading.low;
    return std::floor(reading.low) == reading.low && std::floor(reading.high) == reading.high && steps > 2
        && steps <= 10;
}

std::optional<Detail> detailOf(const DataSet &set)
{
    const Reading &reading = set.reading;
    if (holdsSpans(set))
        return std::nullopt;
    if (reading.kind == Kind::YesNo)
        return Detail::YesNo;
    if (reading.canBeCharted() && reading.entry == Entry::YesNo && set.source.empty())
        return Detail::YesNo;
    if (reading.kind == Kind::Number)
        return reading.entry == Entry::Scale ? std::optional(Detail::Scale) : std::nullopt;
    if (reading.kind != Kind::Mood)
        return std::nullopt;
    if (reading.entry == Entry::Levels || reading.entry == Entry::Scale)
        return reading.entry == Entry::Scale ? Detail::Scale : Detail::Levels;
    // An imported scale is logged the way the file has it.
    return canPick(reading) ? Detail::Scale : Detail::Levels;
}

static bool hasNumbers(const DataSet &set)
{
    return std::any_of(set.records.begin(), set.records.end(),
                       [&](const Record &record) { return set.reading.number(record.text).has_value(); });
}

bool canChangeTo(const DataSet &set, Detail detail)
{
    const auto now = detailOf(set);
    if (!now)
        return false;
    if (*now == detail)
        return true;
    if (detail == Detail::YesNo && !set.source.empty())
        return false;
    if (detail == Detail::Levels && !set.reading.isAboutMood())
        return false;
    if (set.reading.kind == Kind::YesNo)
        return !hasNumbers(set);
    return detail != Detail::Scale || canPick(set.reading) || !hasNumbers(set);
}

void changeTo(DataSet &set, Detail detail)
{
    Reading &reading = set.reading;
    if (!canChangeTo(set, detail) || detailOf(set) == detail)
        return;
    // What is logged from now on is also what the user wants to see first.
    reading.asYesNo = detail == Detail::YesNo;
    if (detail == Detail::YesNo) {
        reading.entry = Entry::YesNo;
        return;
    }
    if (reading.kind == Kind::YesNo)
        reading.kind = Kind::Number;
    // Numbers that are there already keep their meaning.
    if (detail == Detail::Scale && !hasNumbers(set)) {
        reading.low = 1;
        reading.high = 10;
    }
    reading.entry = detail == Detail::Scale ? Entry::Scale : Entry::Levels;
}

void countDoses(DataSet &set)
{
    set.reading.kind = Kind::Number;
    set.reading.entry = Entry::Count;
    set.reading.combine = Combine::Total;
    set.reading.unit.clear();
    set.reading.asYesNo = false;
}

bool cameAsMedication(const DataSet &set)
{
    return set.reading.kind == Kind::Number && set.reading.entry == Entry::Count
        && std::any_of(set.records.begin(), set.records.end(),
                       [](const Record &record) { return !record.here && isClearlyDose(record.text); });
}

void makeMedication(DataSet &set)
{
    set.reading.kind = Kind::Medication;
    set.reading.entry = Entry::Plain;
    set.reading.asYesNo = false;
    set.reading.yes = {};
}

void addLogged(DataSet &set, const DataSet &logged)
{
    for (Record record : logged.records) {
        record.here = true;
        record.id = 0;
        addEntry(set, std::move(record));
    }
    for (Record record : logged.replaced) {
        record.id = 0;
        set.replaced.push_back(std::move(record));
    }
}

}
