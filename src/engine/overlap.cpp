// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "overlap.h"

#include "medication.h"
#include "text.h"

#include <algorithm>
#include <set>
#include <tuple>

namespace basset {
namespace {
// How many times the shared values have to change before two columns with
// different names count as the same data. A few equal values can be chance.
constexpr int EnoughTurns = 5;

// A value in a form that is equal for equal values: 7 and 7.0, or yes and Y.
std::string comparable(const std::string &text, Kind kind, const Reading &reading)
{
    if (kind == Kind::Number && isClearlyDose(text))
        return text; // counted, but not every dose is the same
    if (kind == Kind::Mood || kind == Kind::Number) {
        if (const auto number = reading.number(text))
            return plain(*number, 17);
        if (const auto level = moodLevelFromName(text))
            return "level " + std::to_string(*level);
    }
    if (kind == Kind::YesNo) {
        // A scale and a yes or no can share a data set, when both read as the same.
        if (const auto value = reading.kind == Kind::YesNo ? reading.value(text) : std::nullopt)
            return *value > 0 ? "yes" : "no";
        if (const auto answer = readYesNo(text))
            return *answer ? "yes" : "no";
    }
    return text;
}

// The records at one time that have no equal on the other side.
struct Rest
{
    When when;
    std::vector<const Record *> old;
    std::vector<const Record *> fresh;
};

// Goes through every time in either list. Several records can share a time, such
// as two notes on one day, so they are paired by value. `pair` gets each equal
// pair, and `rest` gets what is left of each time. Stops when `rest` returns false.
template<typename Pair, typename Left>
void walk(const DataSet &set, const std::vector<Record> &records, const Reading &reading, Pair pair, Left rest)
{
    const Kind kind = set.reading.kind;
    const auto equal = [&](const Record &a, const Record &b) {
        return a.text == b.text
            || comparable(a.text, kind, set.reading) == comparable(b.text, kind, reading);
    };
    using Keyed = std::vector<std::pair<std::string, const Record *>>;
    const auto keyed = [kind](const std::vector<const Record *> &from, const Reading &how) {
        Keyed list;
        for (const Record *record : from)
            list.emplace_back(comparable(record->text, kind, how), record);
        std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        return list;
    };

    auto a = set.records.begin();
    auto b = records.begin();
    Rest group;
    while (a != set.records.end() || b != records.end()) {
        group.when = b == records.end() || (a != set.records.end() && a->when < b->when) ? a->when : b->when;
        group.old.clear();
        group.fresh.clear();
        for (; a != set.records.end() && a->when == group.when; ++a)
            group.old.push_back(&*a);
        for (; b != records.end() && b->when == group.when; ++b)
            group.fresh.push_back(&*b);

        if (group.old.size() == 1 && group.fresh.size() == 1) {
            if (equal(*group.old[0], *group.fresh[0])) {
                pair(*group.old[0]);
                group.old.clear();
                group.fresh.clear();
            }
        } else if (!group.old.empty() && !group.fresh.empty()) {
            const Keyed old = keyed(group.old, set.reading);
            const Keyed fresh = keyed(group.fresh, reading);
            group.old.clear();
            group.fresh.clear();
            auto x = old.begin();
            auto y = fresh.begin();
            while (x != old.end() || y != fresh.end()) {
                if (y == fresh.end() || (x != old.end() && x->first < y->first)) {
                    group.old.push_back((x++)->second);
                } else if (x == old.end() || y->first < x->first) {
                    group.fresh.push_back((y++)->second);
                } else {
                    pair(*(x++)->second);
                    ++y;
                }
            }
        }
        if (!rest(group))
            return;
    }
}

bool fits(const Reading &target, const std::vector<Record> &records, const Reading &reading)
{
    if (!target.canBeCharted() && target.kind != Kind::YesNo)
        return true;
    return std::all_of(records.begin(), records.end(), [&](const Record &record) {
        if (target.entry == Entry::Count && isClearlyDose(record.text))
            return true;
        // With another decimal mark, the same text could mean another number.
        // A 1 in the file may mean yes, and the lowest number to the data set.
        if (target.kind == Kind::YesNo && reading.kind == Kind::YesNo)
            return target.value(record.text) && target.value(record.text) == reading.value(record.text);
        return target.value(record.text)
            && (!target.canBeCharted() || target.number(record.text) == reading.number(record.text));
    });
}

bool isOutside(const std::vector<Record> &old, const std::vector<Record> &fresh)
{
    const auto before = [](const When &a, const When &b) {
        return a.isWholeDay() || b.isWholeDay() ? a.day < b.day : a < b;
    };
    return !old.empty() && !fresh.empty()
        && (before(old.back().when, fresh.front().when) || before(fresh.back().when, old.front().when));
}

bool sameName(const DataSet &set, const std::string &column, const Reading &named)
{
    if (!set.reading.unit.empty() && !named.unit.empty() && lower(set.reading.unit) != lower(named.unit))
        return false;
    return lower(set.reading.name) == lower(named.name)
        || (!set.column.empty() && lower(set.column) == lower(column));
}

Join suggestion(const Overlap &overlap)
{
    if (overlap.nothingNew())
        return Join::KeepOld;
    if (!overlap.fits)
        return Join::Separate;
    if (overlap.changed) // mostly different values are probably something else
        return overlap.same >= overlap.changed ? Join::Ask : Join::Separate;
    return overlap.same || overlap.outside ? Join::KeepOld : Join::Separate;
}
}

Overlap compare(const DataSet &set, const std::vector<Record> &records, const Reading &reading,
                bool untilChanged)
{
    Overlap overlap;
    const Record *last = nullptr;
    walk(set, records, reading,
         [&](const Record &record) {
             ++overlap.same;
             overlap.turns += last && last->text != record.text;
             last = &record;
         },
         [&](const Rest &rest) {
             const std::size_t pairs = std::min(rest.old.size(), rest.fresh.size());
             if (pairs && !overlap.changed) {
                 overlap.when = rest.when;
                 overlap.oldText = rest.old[0]->text;
                 overlap.newText = rest.fresh[0]->text;
             }
             overlap.changed += static_cast<int>(pairs);
             overlap.added += static_cast<int>(rest.fresh.size() - pairs);
             return !(untilChanged && overlap.changed);
         });
    if (!(untilChanged && overlap.changed)) {
        overlap.outside = isOutside(set.records, records);
        overlap.fits = fits(set.reading, records, reading);
    }
    return overlap;
}

void addTo(DataSet &set, const std::vector<Record> &records, const Reading &reading, Join join)
{
    std::vector<Record> all;
    std::vector<Record> replaced;
    all.reserve(set.records.size() + records.size());
    walk(set, records, reading, [&](const Record &record) { all.push_back(record); },
         [&](const Rest &rest) {
             const std::size_t pairs = std::min(rest.old.size(), rest.fresh.size());
             const bool useNew = join == Join::UseNew;
             for (std::size_t i = 0; i < rest.old.size(); ++i) {
                 all.push_back(*rest.old[i]);
                 if (useNew && i < pairs) { // the same record, corrected
                     replaced.push_back(*rest.old[i]);
                     replaced.back().id = 0;
                     all.back() = *rest.fresh[i];
                     all.back().id = rest.old[i]->id;
                 }
             }
             for (std::size_t i = pairs; i < rest.fresh.size(); ++i)
                 all.push_back(*rest.fresh[i]);
             return true;
         });
    set.records = std::move(all);
    set.replaced.insert(set.replaced.end(), replaced.begin(), replaced.end());
}

void addAboutDay(DataSet &set, const std::vector<When> &times)
{
    std::set<When> all(set.aboutDay.begin(), set.aboutDay.end());
    all.insert(times.begin(), times.end());
    set.aboutDay.assign(all.begin(), all.end());
}

std::vector<std::optional<Match>> findMatches(const ImportDraft &draft, const std::vector<DataSet> &sets)
{
    struct Candidate
    {
        std::size_t column;
        bool named;
        Match match;
    };
    std::vector<Candidate> candidates;
    const std::size_t columns = draft.columnNames().size();
    for (std::size_t i = 0; i < columns && !sets.empty(); ++i) {
        if (draft.isDateOrTime(i))
            continue;
        // As the file has it, whatever the user typed since.
        Reading reading = draft.readings[i];
        reading.name = draft.columnNames()[i];
        reading.unit.clear();
        takeUnitFromName(reading);
        // Some kinds hold one value for each time, and others can hold several.
        const std::vector<Record> values = draft.records(i, false);
        const std::vector<Record> events = draft.records(i, true);
        for (std::size_t s = 0; s < sets.size(); ++s) {
            const DataSet &set = sets[s];
            const bool named = sameName(set, draft.columnNames()[i], reading);
            Overlap overlap = compare(set, draft.keepsRepeats(set.reading) ? events : values, reading, !named);
            if (!named && (overlap.changed || overlap.turns < EnoughTurns || (overlap.added && !overlap.fits)))
                continue;
            const Join join = suggestion(overlap);
            candidates.push_back({i, named, {s, std::move(overlap), join}});
        }
    }

    // The best matches choose first.
    const auto rank = [](const Candidate &candidate) {
        const Overlap &overlap = candidate.match.overlap;
        return std::make_tuple(overlap.nothingNew(), overlap.same - overlap.changed, candidate.named);
    };
    std::stable_sort(candidates.begin(), candidates.end(),
                     [&](const Candidate &a, const Candidate &b) { return rank(a) > rank(b); });
    std::vector<std::optional<Match>> matches(columns);
    std::vector<bool> taken(sets.size());
    for (Candidate &candidate : candidates) {
        if (matches[candidate.column] || taken[candidate.match.set])
            continue;
        taken[candidate.match.set] = true;
        matches[candidate.column] = std::move(candidate.match);
    }
    return matches;
}

}
