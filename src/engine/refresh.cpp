// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "refresh.h"

#include "entries.h"
#include "medication.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>

namespace basset {
namespace {
constexpr std::size_t FewQuestions = 3; // more than this about one data set are asked as one
constexpr long long Minute = 60 * 1000;
constexpr long long LongestShift = 26 * 60 * Minute; // between any two time zones
constexpr std::size_t EnoughShifted = 3; // to be sure that it is no chance

long long milliseconds(const When &when)
{
    return static_cast<long long>(when.day.number()) * 24 * 60 * Minute + (when.isWholeDay() ? 0 : when.milliseconds);
}

bool sameValue(const Reading &reading, const std::string &a, const std::string &b)
{
    if (a == b)
        return true;
    const auto x = reading.canBeCharted() ? reading.number(a) : std::nullopt;
    return x && x == reading.number(b);
}

// Whether something the user logged is what the source has too, as far as anyone can tell.
bool looksTheSame(const Reading &reading, const Record &ours, const Record &theirs, long long closeBy)
{
    if (ours.when.isWholeDay() != theirs.when.isWholeDay())
        return false;
    if (ours.when.isWholeDay()) // two figures for one day are for the same thing
        return ours.when.day == theirs.when.day;
    if (std::llabs(milliseconds(ours.when) - milliseconds(theirs.when)) > closeBy)
        return false;
    if (reading.kind == Kind::Mood) {
        const auto a = reading.mood(ours.text);
        const auto b = reading.mood(theirs.text);
        if (a && b)
            return moodLevel(*a) == moodLevel(*b);
        const auto answer = readYesNoWord(ours.text);
        return answer && b && *answer == (*b > 0);
    }
    if (reading.kind == Kind::Medication) {
        const auto a = readDose(ours.text, reading);
        const auto b = readDose(theirs.text, reading);
        return a && b && a->skipped == b->skipped
            && (!a->amount || !b->amount || (a->amount == b->amount && a->unit == b->unit));
    }
    return sameValue(reading, ours.text, theirs.text);
}

// Health does not always say in which time zone something was recorded, and then the clock of
// the device counts. After a trip all of those have moved by the same time, and none is new.
void dropShifted(std::vector<Record> &gone, std::vector<Record> &added)
{
    if (gone.size() < EnoughShifted)
        return;
    const auto at = [](const std::vector<Record> &records, long long time, const std::string &text) {
        return std::find_if(records.begin(), records.end(), [&](const Record &record) {
            return !record.when.isWholeDay() && milliseconds(record.when) == time && record.text == text;
        });
    };
    for (const Record &candidate : added) {
        const long long shift = milliseconds(candidate.when) - milliseconds(gone.front().when);
        if (candidate.text != gone.front().text || shift % (15 * Minute) != 0 || std::llabs(shift) > LongestShift)
            continue;
        const bool all = std::all_of(gone.begin(), gone.end(), [&](const Record &record) {
            return !record.when.isWholeDay() && at(added, milliseconds(record.when) + shift, record.text) != added.end();
        });
        if (!all)
            continue;
        for (const Record &record : gone)
            added.erase(at(added, milliseconds(record.when) + shift, record.text));
        gone.clear();
        return;
    }
}

void ask(Refresh &refresh, Question::What what, std::size_t set, std::vector<Question::Item> items)
{
    if (items.size() > FewQuestions) {
        refresh.questions.push_back({what, set, std::move(items)});
        return;
    }
    for (Question::Item &item : items)
        refresh.questions.push_back({what, set, {std::move(item)}});
}

// The item of the recipe that a data set came from. Each medication has a column of its own.
const RecipeItem *itemFor(const Recipe &recipe, const DataSet &set)
{
    const auto item = [](const auto &found) -> const RecipeItem * { return found ? &*found : nullptr; };
    return set.column == "Mood" ? item(recipe.mood) : set.column == "Sleep" ? item(recipe.sleep)
        : set.column == "Steps" ? item(recipe.steps) : item(recipe.medications);
}

void compare(Refresh &refresh, const DataSet &set, std::size_t place, const std::vector<Record> &theirs,
             const RecipeItem &item)
{
    const Reading &reading = set.reading;
    std::map<When, std::vector<const Record *>> ours;
    for (const Record &record : set.records) {
        if (!record.here)
            ours[record.when].push_back(&record);
    }
    std::map<When, std::vector<const Record *>> gaveWay;
    for (const Record &record : set.replaced)
        gaveWay[record.when].push_back(&record);
    const auto take = [&](std::vector<const Record *> &from, const Record &record) {
        const auto same = std::find_if(from.begin(), from.end(), [&](const Record *other) {
            return sameValue(reading, other->text, record.text);
        });
        if (same == from.end())
            return false;
        from.erase(same);
        return true;
    };

    std::vector<Record> open; // that have no equal here
    for (const Record &record : theirs) {
        const auto there = ours.find(record.when);
        if (there == ours.end() || !take(there->second, record))
            open.push_back(record);
    }
    std::vector<Record> added;
    std::vector<Question::Item> changed;
    std::set<When> known; // times where the user already chose
    for (const Record &record : open) {
        // The user corrected it, deleted it, or chose the other one before.
        if (const auto old = gaveWay.find(record.when); old != gaveWay.end() && take(old->second, record)) {
            known.insert(record.when);
            continue;
        }
        const auto there = ours.find(record.when);
        if (there != ours.end() && !there->second.empty()) {
            changed.push_back({*there->second.front(), record});
            there->second.erase(there->second.begin());
        } else {
            added.push_back(record);
        }
    }
    std::vector<Record> gone;
    for (const auto &[when, records] : ours) {
        for (const Record *record : records) {
            if (!known.count(when))
                gone.push_back(*record);
        }
    }
    dropShifted(gone, added);

    // Steps logged here are on top of what a phone counted, so they are never the same ones.
    std::vector<Question::Item> twice;
    if (reading.kind != Kind::Number || reading.combine != Combine::Total || reading.entry == Entry::Count) {
        for (const Record &record : set.records) {
            if (!record.here || (record.health && record.health->saved)) // the source has that one already
                continue;
            auto best = added.end();
            for (auto it = added.begin(); it != added.end(); ++it) {
                const auto distance = [&](const Record &other) {
                    return std::llabs(milliseconds(other.when) - milliseconds(record.when));
                };
                if (looksTheSame(reading, record, *it, item.sameEntryWithin * Minute)
                    && (best == added.end() || distance(*it) < distance(*best)))
                    best = it;
            }
            if (best == added.end())
                continue;
            twice.push_back({record, *best});
            added.erase(best);
        }
    }

    News news{place, std::move(added), {}};
    if (reading.kind == Kind::Number && !item.askWhenChanged)
        news.updated = std::move(changed);
    else
        ask(refresh, Question::Changed, place, std::move(changed));
    if (!news.added.empty() || !news.updated.empty())
        refresh.news.push_back(std::move(news));
    std::vector<Question::Item> missing;
    for (Record &record : gone)
        missing.push_back({std::move(record), {}});
    ask(refresh, Question::Gone, place, std::move(missing));
    ask(refresh, Question::Twice, place, std::move(twice));
}

// Takes it out of the records. False if it isn't there.
bool takeOut(DataSet &set, const Record &record)
{
    for (const std::size_t place : entriesAt(set, record.when)) {
        if (set.records[place].text == record.text && set.records[place].here == record.here) {
            deleteEntry(set, place);
            return true;
        }
    }
    return false;
}

// The same record, with what the source says.
void takeTheirs(DataSet &set, const Question::Item &item)
{
    if (!takeOut(set, item.ours))
        return;
    Record theirs = item.theirs;
    theirs.id = item.ours.id;
    addEntry(set, std::move(theirs));
}

void keepOurs(DataSet &set, const Record &record)
{
    for (const std::size_t place : entriesAt(set, record.when)) {
        if (set.records[place].text == record.text) {
            set.records[place].here = true;
            set.records[place].health.reset();
        }
    }
}
}

Recipe mostCareful(const Recipe &builtIn, const std::vector<Recipe> &used)
{
    Recipe rules = builtIn;
    const auto take = [&](auto item) {
        if (!(rules.*item))
            return;
        bool asks = used.empty() && (rules.*item)->askWhenChanged;
        int within = used.empty() ? (rules.*item)->sameEntryWithin : 0;
        for (const Recipe &recipe : used) {
            const auto &rule = recipe.*item ? recipe.*item : builtIn.*item;
            asks = asks || rule->askWhenChanged;
            within = std::max(within, rule->sameEntryWithin);
        }
        (rules.*item)->askWhenChanged = asks;
        (rules.*item)->sameEntryWithin = within;
    };
    take(&Recipe::mood);
    take(&Recipe::sleep);
    take(&Recipe::steps);
    take(&Recipe::medications);
    return rules;
}

Refresh lookForNews(const Project &project, const ImportDraft &draft, const Recipe &recipe,
                    const std::set<std::string> &missing)
{
    Refresh refresh;
    for (std::size_t column = 0; column < draft.columnNames().size(); ++column) {
        if (draft.isDateOrTime(column))
            continue;
        const std::string &name = draft.columnNames()[column];
        const auto isIt = [&](const DataSet &set) { return set.source == recipe.source && set.column == name; };
        const auto set = std::find_if(project.dataSets.begin(), project.dataSets.end(), isIt);
        if (set == project.dataSets.end()) {
            refresh.others.push_back(name);
            continue;
        }
        if (const auto plan = draft.plans.find(column); plan != draft.plans.end()) {
            DosePlan now = set->reading.medication.plan;
            update(now, plan->second, draft.plansKnown);
            if (!(now == set->reading.medication.plan))
                refresh.plans[static_cast<std::size_t>(set - project.dataSets.begin())] = std::move(now);
        }
        const auto theirs = draft.records(column, true);
        // Nothing at all most likely means that the app is not allowed to read it.
        if (set->reading.kind == Kind::LeaveOut || theirs.empty())
            continue;
        const auto place = static_cast<std::size_t>(set - project.dataSets.begin());
        if (const RecipeItem *item = itemFor(recipe, *set))
            compare(refresh, *set, place, theirs, *item);
        if (const auto it = draft.aboutDay.find(column); it != draft.aboutDay.end())
            refresh.aboutDay[place] = it->second;
    }
    for (std::size_t place = 0; place < project.dataSets.size() && !missing.empty(); ++place) {
        std::vector<Question::Item> gone;
        for (const Record &record : project.dataSets[place].records) {
            if (record.health && missing.count(record.health->id))
                gone.push_back({record, {}});
        }
        ask(refresh, Question::Gone, place, std::move(gone));
    }
    return refresh;
}

void applyPlans(const Refresh &refresh, Project &project)
{
    for (const auto &[place, plan] : refresh.plans)
        project.dataSets[place].reading.medication.plan = plan;
}

void apply(const Refresh &refresh, Project &project)
{
    applyPlans(refresh, project);
    for (const News &news : refresh.news) {
        DataSet &set = project.dataSets[news.set];
        for (const Record &record : news.added)
            addEntry(set, record);
        for (const Question::Item &item : news.updated)
            takeTheirs(set, item);
    }
    for (const Question &question : refresh.questions) {
        if (!question.answer)
            continue;
        DataSet &set = project.dataSets[question.set];
        for (const Question::Item &item : question.items) {
            switch (question.what) {
            case Question::Changed:
                if (!*question.answer) {
                    keepOurs(set, item.ours);
                    set.replaced.push_back(item.theirs);
                } else {
                    takeTheirs(set, item);
                }
                break;
            case Question::Gone:
                if (*question.answer)
                    takeOut(set, item.ours);
                else
                    keepOurs(set, item.ours);
                break;
            case Question::Twice:
                if (*question.answer)
                    takeOut(set, item.ours);
                addEntry(set, item.theirs);
                break;
            }
        }
    }
    for (const auto &[place, times] : refresh.aboutDay) {
        DataSet &set = project.dataSets[place];
        std::set<When> all(set.aboutDay.begin(), set.aboutDay.end());
        for (const When &when : times) {
            if (!entriesAt(set, when).empty())
                all.insert(when);
        }
        set.aboutDay.assign(all.begin(), all.end());
    }
}

}
