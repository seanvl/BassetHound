// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "refresh.h"

#include "check.h"
#include "helpers.h"
#include "entries.h"
#include "health.h"
#include "wholeproject.h"

using namespace basset;

namespace {
constexpr long long Minute = 60 * 1000;
constexpr long long Hour = 60 * Minute;
constexpr long long FullDay = 24 * Hour;

HealthRecords health()
{
    HealthRecords records;
    records.today = Day(20010);
    for (int day = 20000; day < 20008; ++day) {
        records.moods.push_back({{day * FullDay + 21 * Hour, 0}, day % 2 ? 0.5 : -0.5, false});
        records.steps.push_back({Day(day), 1000.0 + day});
    }
    return records;
}

ImportDraft draftOf(const HealthRecords &records)
{
    FileError error;
    ImportDraft draft = readHealth(records, healthRecipe(), error);
    SAME(error.title, "");
    return draft;
}

Project projectOf(const HealthRecords &records)
{
    Project project;
    project.id = "p"; // without one, it can't be read back
    project.dataSets = draftOf(records).dataSets();
    for (DataSet &set : project.dataSets) {
        set.id = set.column;
        set.source = "Apple Health";
    }
    return project;
}

Refresh look(const Project &project, const HealthRecords &records)
{
    return lookForNews(project, draftOf(records), healthRecipe());
}

When at(int day, long long time)
{
    return {Day(day), static_cast<int>(time)};
}

void newRecords()
{
    HealthRecords records = health();
    Project project = projectOf(records);
    CHECK(look(project, records).nothingNew());

    records.moods.push_back({{20008 * FullDay + 9 * Hour, 0}, 0.9, true});
    records.steps.back().count = 5000; // a watch that sent its steps later
    records.steps.push_back({Day(20008), 42});
    records.sleep.push_back({{20007 * FullDay, 0}, {20007 * FullDay + 8 * Hour, 0}});
    const Refresh refresh = look(project, records);
    SAME(refresh.questions.size(), 0u);
    SAME(refresh.news.size(), 2u);
    SAME(refresh.news[1].updated.size(), 1u);
    SAME(refresh.others.size(), 1u);
    apply(refresh, project);
    SAME(project.dataSets[0].records.size(), 9u);
    SAME(project.dataSets[0].aboutDay.size(), 1u);
    SAME(project.dataSets[1].records[7].text, "5000");
    SAME(project.dataSets[1].replaced[0].text, "21007");
    CHECK(look(project, records).nothingNew());

    // Being allowed to read less doesn't look like deleted records.
    records.moods.clear();
    CHECK(look(project, records).nothingNew());
}

void changedAndGone()
{
    HealthRecords records = health();
    const Project before = projectOf(records);
    records.moods[2].value = 0.1;
    records.moods.erase(records.moods.begin() + 5);
    Refresh refresh = look(before, records);
    CHECK(refresh.news.empty());
    SAME(refresh.questions.size(), 2u);
    CHECK(refresh.questions[0].what == Question::Changed);
    SAME(refresh.questions[0].items[0].theirs.text, "0.1");
    CHECK(refresh.questions[1].what == Question::Gone);

    // Without an answer nothing happens, and it is asked again.
    Project project = before;
    apply(refresh, project);
    SAME(look(project, records).questions.size(), 2u);
    CHECK(writeProject(project) == writeProject(before));

    for (const bool answer : {true, false}) {
        project = before;
        for (Question &question : refresh.questions)
            question.answer = answer;
        apply(refresh, project);
        const DataSet &mood = project.dataSets[0];
        SAME(mood.records.size(), answer ? 7u : 8u);
        SAME(mood.records[2].text, answer ? "0.1" : "-0.5");
        SAME(mood.replaced.size(), answer ? 2u : 1u);
        // It is not asked again, also after the project was closed.
        const auto reopened = readProject(writeProject(project));
        CHECK(reopened.has_value());
        if (reopened)
            CHECK(look(*reopened, records).nothingNew());
    }

    // Many at once are one question.
    records.moods.resize(3);
    SAME(look(before, records).questions.size(), 2u);
    SAME(look(before, records).questions[1].items.size(), 5u);
}

void ownChangesStay()
{
    const HealthRecords records = health();
    Project project = projectOf(records);
    DataSet &mood = project.dataSets[0];
    correctEntry(mood, 0, {mood.records[0].when, "0.7", true});
    correctEntry(mood, 1, {at(20001, 8 * Hour), "0.5", true}); // at another time
    deleteEntry(mood, 4);
    CHECK(look(project, records).nothingNew());
}

void loggedTwice()
{
    HealthRecords records = health();
    Project before = projectOf(records);
    addEntry(before.dataSets[0], {at(20008, 8 * Hour), "Pleasant", true});
    addEntry(before.dataSets[0], {at(20008, 12 * Hour), "yes", true});
    addEntry(before.dataSets[0], {at(20008, 18 * Hour), "Unpleasant", true});
    addEntry(before.dataSets[1], {{Day(20008)}, "300", true});
    records.moods.push_back({{20008 * FullDay + 8 * Hour + 2 * Minute, 0}, 0.6, false}); // Pleasant
    records.moods.push_back({{20008 * FullDay + 12 * Hour + 9 * Minute, 0}, 0.2, false}); // a yes
    records.moods.push_back({{20008 * FullDay + 18 * Hour, 0}, 0.6, false}); // not the same
    records.steps.push_back({Day(20008), 42}); // on top of the ones logged here
    Refresh refresh = look(before, records);
    SAME(refresh.questions.size(), 2u);
    CHECK(refresh.questions[0].what == Question::Twice);
    SAME(refresh.news.size(), 2u);
    for (const bool once : {true, false}) {
        Project project = before;
        for (Question &question : refresh.questions)
            question.answer = once;
        apply(refresh, project);
        SAME(project.dataSets[0].records.size(), once ? 12u : 14u);
        CHECK(look(project, records).nothingNew());
    }
}

// A mood that the app saved in Health itself. Health's copy never gets here.
void savedThere()
{
    HealthRecords records = health();
    Project before = projectOf(records);
    Record logged{at(20008, 8 * Hour), "Pleasant", true};
    logged.health = HealthLink{"one", 1, 0, true};
    addEntry(before.dataSets[0], logged);
    records.moods.push_back({{20008 * FullDay + 8 * Hour + 2 * Minute, 0}, 0.6, false}); // another one
    CHECK(look(before, records).questions.empty());

    Refresh refresh = lookForNews(before, draftOf(records), healthRecipe(), {"one", "of another project"});
    SAME(refresh.questions.size(), 1u);
    CHECK(refresh.questions[0].what == Question::Gone);
    for (const bool gone : {true, false}) {
        Project project = before;
        refresh.questions[0].answer = gone;
        apply(refresh, project);
        SAME(project.dataSets[0].records.size(), gone ? 9u : 10u);
        for (const Record &record : project.dataSets[0].records)
            CHECK(!record.health); // one that is kept is only here from now on
    }
}

// Where Health does not say the time zone, the same records come back at other times.
void afterTrip()
{
    HealthRecords records = health();
    const Project project = projectOf(records);
    for (auto &mood : records.moods)
        mood.when.offset = -5 * 60;
    CHECK(look(project, records).nothingNew());
    records.moods.push_back({{20009 * FullDay, 0}, 0.3, false});
    const Refresh refresh = look(project, records);
    SAME(refresh.news.size(), 1u);
    SAME(refresh.news[0].added.size(), 1u);
    CHECK(refresh.questions.empty());
}
}

int main()
{
    newRecords();
    changedAndGone();
    ownChangesStay();
    loggedTwice();
    savedThere();
    afterTrip();
    return report();
}
