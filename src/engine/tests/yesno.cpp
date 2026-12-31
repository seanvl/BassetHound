// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Everything as yes or no, and entries made by hand.

#include "entries.h"
#include "helpers.h"
#include "words.h"
#include "yesno.h"

using namespace basset;

static Reading readingOf(Kind kind, const std::string &name = "Thing")
{
    Reading reading;
    reading.name = name;
    reading.kind = kind;
    return reading;
}

static std::vector<Record> records(const std::vector<std::string> &texts)
{
    std::vector<Record> list;
    for (std::size_t i = 0; i < texts.size(); ++i)
        list.push_back({{Day(static_cast<int>(i)), When::WholeDay}, texts[i]});
    return list;
}

static std::string answers(const YesDays &days)
{
    std::string text;
    for (const auto &[day, yes] : days)
        text += yes ? 'y' : 'n';
    return text;
}

static void suggestions()
{
    const auto from = [](const std::vector<double> &values) {
        DailyValues days;
        for (std::size_t i = 0; i < values.size(); ++i)
            days[Day(static_cast<int>(i))] = values[i];
        return suggestedFrom(days);
    };
    SAME(from({}), 0.0);
    SAME(from({5, 5, 5}), 5.0);
    SAME(from({0, 0, 0, 0, 3, 8}), 3.0); // most days have none
    SAME(from({5, 6.1, 7.4333, 8, 9.2}), 7.4); // rounded, as a person would say it
    SAME(from({2000, 4100, 7345, 9000, 15000}), 7300.0);

    // Mood is yes above Neutral, on any scale it was written in.
    Reading mood = readingOf(Kind::Mood, "Mood");
    mood.low = 1;
    mood.high = 7;
    SAME(answers(yesDays(records({"4", "5", "Neutral", "Slightly Pleasant", "7"}), mood)), "nynyy");
    mood.yes.from = 2;
    SAME(answers(yesDays(records({"5", "6"}), mood)), "ny");

    Reading sleep = readingOf(Kind::Number);
    SAME(answers(yesDays(records({"6", "7", "8"}), sleep)), "nyy");
    sleep.yes.below = true;
    SAME(answers(yesDays(records({"6", "7", "8"}), sleep)), "yyn");

    Reading place = readingOf(Kind::Category);
    SAME(answers(yesDays(records({"Home", "Out", "Home", "Office"}), place)), "ynyn"); // the usual one
    place.yes.words = {"Out", "Office"};
    SAME(answers(yesDays(records({"Home", "Out", "Home", "Office"}), place)), "nyny");
    SAME(yesDays(records({"text"}), readingOf(Kind::Note)).size(), 0u);
}

static void mixes()
{
    // Ten days with both things: eight good ones when the other was yes too.
    YesDays first;
    YesDays other;
    for (int i = 0; i < 16; ++i) {
        first[Day(i)] = i < 8 || i == 15;
        other[Day(i)] = i < 10;
    }
    first.erase(Day(12));
    const Mixes found = mixesOf(first, {other}, Day(0), Day(16));
    SAME(found.leftOut, 2); // the day taken out, and one that has nothing at all
    SAME(found.mixes.size(), 2u);
    SAME(found.mixes[0].days(), 10);
    NEAR(found.mixes[0].share(), 0.8, 1e-12);
    CHECK(found.mixes[0].against() == (std::vector<Day>{Day(8), Day(9)}));
    CHECK(found.mixes[1].against() == std::vector<Day>{Day(15)});

    const auto mix = [](int yes, int no) {
        Mix made;
        made.yes.resize(std::size_t(yes));
        made.no.resize(std::size_t(no));
        return int(made.against().size());
    };
    SAME(mix(7, 3), 3); // exactly 7 in 10
    SAME(mix(3, 7), 3);
    SAME(mix(6, 4), 0); // no pattern
    SAME(mix(3, 1), 0); // too few days to call it one
    SAME(mixesOf(first, {}, Day(0), Day(16)).mixes.size(), 1u);
    SAME(mixesOf(first, {YesDays()}, Day(0), Day(16)).mixes.size(), 0u);
}

// From yes or no to a scale and back. What was logged stays as it was written, and all
// of it can still be compared as yes or no.
static void addingDetail()
{
    DataSet set{"d", readingOf(Kind::Mood, "Mood"), {}, {}, records({"yes", "no"}), {}};
    set.reading.asYesNo = true;
    set.reading.entry = Entry::YesNo;
    CHECK(chartReading(set).kind == Kind::YesNo); // no level to draw yet
    CHECK(detailOf(set) == Detail::YesNo);
    CHECK(canChangeTo(set, Detail::Levels));
    changeTo(set, Detail::Scale);
    CHECK(set.reading.kind == Kind::Mood && set.reading.low == 1 && set.reading.high == 10);
    addEntry(set, {{Day(2), When::WholeDay}, "9"});
    addEntry(set, {{Day(3), When::WholeDay}, "1"});
    SAME(answers(yesDays(set.records, set.reading)), "ynyn");
    changeTo(set, Detail::Levels);
    addEntry(set, {{Day(4), When::WholeDay}, "Pleasant"});
    SAME(answers(yesDays(set.records, set.reading)), "ynyny");
    SAME(*set.reading.value("9"), 2 * 8.0 / 9 - 1); // the scale is remembered
    changeTo(set, Detail::YesNo);
    SAME(answers(yesDays(set.records, set.reading)), "ynyny"); // 1 is the lowest here, not yes
    SAME(set.records[2].text, "9");
    CHECK(set.reading.kind == Kind::Mood && set.reading.asYesNo);
    CHECK(chartReading(set).kind == Kind::Mood); // over time it stays on its own scale
    SAME(daily(set.records, chartReading(set)).size(), 3u); // the answers have no place there
    CHECK(layerReading(set).kind == Kind::YesNo);

    // What came from somewhere else is logged on its own scale, also while shown as yes or no.
    DataSet health{"h", readingOf(Kind::Mood, "Mood"), "Apple Health", {}, records({"0.5", "-0.2"}), {}};
    health.reading.asYesNo = true;
    CHECK(detailOf(health) == Detail::Levels);
    CHECK(!canChangeTo(health, Detail::YesNo));
    SAME(answers(yesDays(health.records, health.reading)), "yn");

    // A day with both kinds of answers counts all of them.
    changeTo(set, Detail::Scale);
    set.reading.combine = Combine::Last;
    addEntry(set, {{Day(0), 1000}, "2"});
    SAME(answers(yesDays(set.records, set.reading)).substr(0, 1), "n");

    // Here 1 already means yes, so numbers would be read wrong.
    DataSet ones{"e", readingOf(Kind::YesNo), {}, {}, records({"1", "0"}), {}};
    CHECK(!canChangeTo(ones, Detail::Scale));
    changeTo(ones, Detail::Scale);
    CHECK(ones.reading.kind == Kind::YesNo);

    DataSet pain{"f", readingOf(Kind::YesNo), {}, {}, records({"yes"}), {}};
    CHECK(!canChangeTo(pain, Detail::Levels)); // not a mood
    changeTo(pain, Detail::Scale);
    addEntry(pain, {{Day(1), When::WholeDay}, "5"});
    addEntry(pain, {{Day(2), When::WholeDay}, "6"});
    SAME(answers(yesDays(pain.records, pain.reading)), "yny");
    CHECK(!detailOf({"n", readingOf(Kind::Number), {}, {}, {}, {}})); // hours of sleep are not a scale
}

static void entriesKeepTheirOrder()
{
    DataSet set{"d", readingOf(Kind::Number), {}, {}, {}, {}};
    SAME(addEntry(set, {{Day(5), 100}, "b"}), 0u);
    SAME(addEntry(set, {{Day(5), When::WholeDay}, "a"}), 0u);
    SAME(addEntry(set, {{Day(5), 100}, "c"}), 2u);
    SAME(entriesAt(set, {Day(5), 100}).size(), 2u);
    SAME(entriesAt(set, {Day(6), 100}).size(), 0u);
    SAME(correctEntry(set, 0, {{Day(9), When::WholeDay}, "z"}), 2u);
    deleteEntry(set, 0);
    SAME(set.records.size(), 2u);
    SAME(set.replaced.size(), 2u); // both old values are still in the file
    SAME(set.replaced[0].text, "a");
}

static void saving()
{
    Project project{"p", "Mine", "d", "", {}, {}, {}, false, {}};
    DataSet set{"d", readingOf(Kind::Mood, "Mood"), {}, {}, records({"yes"}), {}};
    set.reading.asYesNo = true;
    set.reading.entry = Entry::YesNo;
    set.reading.yes.yes = "Happy";
    set.reading.yes.from = 2;
    project.dataSets = {set, {"n", readingOf(Kind::Number), {}, {}, {}, {}}, {"c", readingOf(Kind::Category), {}, {}, {}, {}}};
    project.dataSets[1].reading.entry = Entry::Scale;
    project.dataSets[2].reading.yes.words = {"a", "b"};
    SAME(project.mainMeasure()->id, "d"); // chosen, though there is a number
    CHECK(project.opensAsYesNo());
    project.mainSet.clear();
    SAME(project.mainMeasure()->id, "d"); // not chosen, so a mood comes first
    project.mainSet = "n";
    CHECK(!project.opensAsYesNo());
    project.mainSet = "d";
    project.view = View::YesNo;
    project.yesRules[Layer::Rain].from = 2.5;
    const std::string text = project.write();
    const auto loaded = Project::read(text);
    CHECK(loaded.has_value());
    SAME(loaded->write(), text);
    CHECK(loaded->dataSets[0].reading.kind == Kind::Mood && loaded->dataSets[0].reading.asYesNo && loaded->opensAsYesNo());
    CHECK(loaded->dataSets[0].reading.entry == Entry::YesNo);
    SAME(loaded->dataSets[0].reading.yes.yes, "Happy");
    SAME(*loaded->dataSets[0].reading.yes.from, 2.0);
    CHECK(loaded->dataSets[1].reading.entry == Entry::Scale);
    SAME(loaded->dataSets[2].reading.yes.words.size(), 2u);
    SAME(*loaded->yesRules.at(Layer::Rain).from, 2.5);

    // What a newer app says in the same places is written back.
    const std::string newer = R"({"format":1,"id":"p","dataSets":[{"id":"d","kind":"yes-no","combine":"last",)"
        R"("records":[],"entry":"wheel","detail":"color","yes":{"no":"Bad","hue":3}}],"view":"rings",)"
        R"("yesRules":{"moonlight":{"from":1},"rain":{"tilt":2}}})";
    const auto kept = Project::read(newer);
    CHECK(kept.has_value());
    const Json again = *Json::read(kept->write());
    SAME(again["view"].toText(), "rings");
    SAME(again["yesRules"].write(), R"({"rain":{"tilt":2},"moonlight":{"from":1}})");
    SAME(again["dataSets"].at(0)["entry"].toText(), "wheel");
    SAME(again["dataSets"].at(0)["detail"].toText(), "color");
    SAME(again["dataSets"].at(0)["yes"].write(), R"({"no":"Bad","hue":3})");
}

// Projects from before showing as yes or no was only a way to look at it.
static void olderProjects()
{
    const auto load = [](const std::string &more, const std::string &records) {
        const auto project = Project::read(R"({"format":1,"id":"p","dataSets":[{"id":"d","name":"Mood","kind":"yes-no",)"
                                           R"("combine":"average","low":-1,"high":1,"detail":"mood",)" + more
                                           + R"("records":[)" + records + "]}]}");
        CHECK(project.has_value());
        return *project;
    };
    const Project health = load(R"("source":"Apple Health",)",
                                R"(["2026-03-01T20:00:00.000","0.5"],["2026-03-02T20:00:00.000","-0.4"],["2026-03-03T08:00:00.000","yes"])");
    const DataSet &set = health.dataSets[0];
    CHECK(set.reading.kind == Kind::Mood && set.reading.asYesNo && health.opensAsYesNo());
    CHECK(!set.records[0].here && !set.records[1].here && set.records[2].here);
    const DailyValues days = daily(set.records, chartReading(set));
    SAME(days.size(), 2u);
    NEAR(days.begin()->second, 0.5, 1e-12);
    SAME(answers(yesDays(set.records, set.reading)), "yny"); // and all of them as yes or no
    CHECK(detailOf(set) == Detail::Levels);
    const Json again = *Json::read(health.write());
    SAME(again["dataSets"].at(0)["kind"].toText(), "yes-no"); // an older app still reads it
    SAME(again["dataSets"].at(0)["records"].items().size(), 3u);
    SAME(again["dataSets"].at(0)["loggedHere"].items().size(), 1u);

    const Project own = load("", R"(["2026-03-01T20:00:00.000","yes"])");
    CHECK(detailOf(own.dataSets[0]) == Detail::YesNo); // logged here as yes or no, and it stays that way
}

static void sentences()
{
    Reading mood = readingOf(Kind::YesNo, "Mood");
    const auto say = [&] { return inWords({Verdict::Link, 0.4, 100, 0}, mood, wordsFor(Layer::Daylight)).sentence; };
    SAME(say(), "Longer days went with more days with Mood.");
    mood.detail = Kind::Mood;
    SAME(say(), "Longer days went with more days with a good mood.");
    mood.yes.yes = "Happy";
    SAME(say(), "Longer days went with more \u201cHappy\u201d days.");
}

int main()
{
    suggestions();
    mixes();
    addingDetail();
    entriesKeepTheirOrder();
    saving();
    olderProjects();
    sentences();
    return report();
}
