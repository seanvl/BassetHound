// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Saved projects and folders. Nothing in them may ever get lost.

#include "helpers.h"
#include "json.h"
#include "library.h"
#include "project.h"
#include "wholeproject.h"

using namespace basset;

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
    const auto loaded = readProject(writeProject(project));
    CHECK(loaded.has_value());
    SAME(writeProject(*loaded), writeProject(project));
    SAME(loaded->name, project.name);
    SAME(loaded->city->place.latitude, 59.91);
    CHECK(loaded->layers == project.layers);
    CHECK(loaded->weather[0].figures == project.weather[0].figures); // the missing day stays missing
    SAME(loaded->weather[0].asked.number(), 20460);
    SAME(loaded->recordedDays()->first.toString(), "2026-01-01");
    SAME(loaded->recordedDays()->last.toString(), "2026-01-02");
    // A project from before there were cities and layers.
    const auto older = readProject(R"({"format": 1, "id": "x", "dataSets": []})");
    CHECK(older && !older->city && older->layers.empty() && !older->recordedDays());
    SAME(loaded->mainMeasure()->id, "d1");
    // Without a choice, mood comes before what was there first.
    Project several{"p2", "Several", "gone", "", readFile("Date,Sleep,Mood\n2026-01-01,7,5\n").dataSets(),
                    {}, {}, false, {}};
    SAME(several.mainMeasure()->reading.name, "Mood");
    SAME(loaded->dataSets[1].records[0].text, "a, b\nc");
    SAME(loaded->dataSets[0].records[0].when.toString(), "2026-01-01T08:00:00.000");
    SAME(loaded->dataSets[1].source, "x.csv");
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
    auto project = readProject(file(R"(["moonlight","rain",{"new":1},"daylight"])", newer));
    CHECK(project.has_value());
    const auto saved = [&](const char *name) { return (*Json::read(writeProject(*project)))[name].write(); };
    SAME(saved("weather"), newer);
    SAME(saved("layers"), R"(["moonlight","rain",{"new":1},"daylight"])");
    project->layers = {Layer::Daylight, Layer::Snow};
    SAME(saved("layers"), R"(["moonlight",{"new":1},"daylight","snow"])");

    // More days before the first one: each figure stays with its own day.
    addWeather(project->weather, {{59.5, 10.5}, {*Day::from(2026, 1, 1), *Day::from(2026, 1, 2)},
                                  *Day::from(2026, 1, 6), "v3", {{Layer::Temperature, {{*Day::from(2026, 1, 1), 9}}}}});
    SAME(project->weather.size(), std::size_t(2)); // the other place is still there
    const auto grown = *Json::read(writeProject(*project));
    SAME(grown["weather"].at(0)["figures"].write(),
         R"({"temperature":[9,1.5,null],"wind":[null,null,{"gust":8}]})");
    SAME(grown["weather"].at(0)["hours"].write(), "[1,2]");

    // With something this app can't keep, the project is left alone.
    const std::string start = R"([{"first":"2026-01-02","last":"2026-01-03","asked":"2026-01-05","figures":)";
    CHECK(readProject(file("[]", start + R"({"rain":[1,2]}}])")).has_value());
    for (const std::string figures : {R"({"rain":[1,2,3]})", R"({"rain":[1,"wet"]})", R"({"wind":{"a":1}})"})
        CHECK(!readProject(file("[]", start + figures + "}]")));
    CHECK(!readProject(file("[]", R"([{"first":"?"}])")));
    CHECK(!readProject(file("[]", R"({"days":[]})")));
}

// The project's own data as layers.
static void dataLayers()
{
    Project project{"p", "Mine", "", "", readFile("Date,Mood,Sleep,Note\n2026-01-01,5,7,\"a, b\"\n").dataSets(), {}, {}, false, {}};
    const std::vector<std::string> ids{"mood", "sleep", "note"};
    for (std::size_t i = 0; i < ids.size(); ++i)
        project.dataSets[i].id = ids[i];
    project.dataSets[2].reading.kind = Kind::Note;
    project.mainSet = "mood";
    project.layers = {std::string("sleep"), Layer::Rain, std::string("mood"), std::string("note"), std::string("gone")};
    // Only what can be drawn now is shown, but the choice is kept.
    CHECK(project.shownLayers() == std::vector<ChartItem>({std::string("sleep"), Layer::Rain}));
    auto loaded = readProject(writeProject(project));
    CHECK(loaded && loaded->layers == project.layers);
    SAME((*Json::read(writeProject(project)))["layers"].write(), R"(["data:sleep","rain","data:mood","data:note","data:gone"])");
    loaded->mainSet = "sleep";
    CHECK(loaded->shownLayers() == std::vector<ChartItem>({Layer::Rain, std::string("mood")}));
    // The order is the user's, also when it changes.
    loaded->layers = {Layer::Rain, std::string("mood"), std::string("sleep")};
    CHECK(readProject(writeProject(*loaded))->layers == loaded->layers);
    // Taking one off works, and what a newer app saved keeps its place.
    auto newer = readProject(R"({"format":1,"id":"p","dataSets":[],"layers":["data:a","moonlight","data:b","data:"]})");
    newer->layers = {std::string("b")};
    SAME((*Json::read(writeProject(*newer)))["layers"].write(), R"(["moonlight","data:b","data:"])");
}

// The dots are off until the user turns them on, and can be turned off again.
static void dots()
{
    auto project = readProject(R"({"format":1,"id":"p","dataSets":[]})");
    CHECK(project && !project->showDots);
    project->showDots = true;
    project = readProject(writeProject(*project));
    CHECK(project && project->showDots);
    project->showDots = false;
    CHECK(!readProject(writeProject(*project))->showDots);
}

// What goes with the data is apart from how one project shows it.
static void factsAndUse()
{
    DataSet set = readFile("Date,Mood\n2026-01-01,Pleasant\n").dataSets()[0];
    set.reading.asYesNo = true;
    set.reading.combine = Combine::Highest;
    set.reading.unit = "level";
    set.reading.medication = {true, Unmarked::Taken};
    const Json facts = factsOf(set);
    const Json use = useOf(set);
    for (const char *name : {"asYesNo", "byDose"}) {
        CHECK(facts[name].type() == Json::Null);
        CHECK(use[name].toBool());
    }
    SAME(use["unit"].toText(), "");
    // What counts as after a dose is there only once it was changed.
    CHECK(use["hoursAfterDose"].type() == Json::Null && use["morningUntil"].type() == Json::Null);
    set.reading.medication.after = {24, 15};
    DataSet again = set;
    again.reading.medication.after = {};
    readUse(again, useOf(set));
    SAME(again.reading.medication.after.hours, 24);
    SAME(again.reading.medication.after.morningUntil, 15);
    CHECK(factsOf(set)["hoursAfterDose"].type() == Json::Null);
    // What the app can't follow is not followed, and not lost.
    for (const char *odd : {R"({"hoursAfterDose":0,"morningUntil":24})", R"({"hoursAfterDose":1e99,"morningUntil":12.5})",
                            R"({"hoursAfterDose":"all","morningUntil":-3})"}) {
        const Json given = *Json::read(odd);
        readUse(again, given);
        SAME(again.reading.medication.after.hours, 12);
        SAME(again.reading.medication.after.morningUntil, 12);
        SAME(useOf(again)["hoursAfterDose"].write(), given["hoursAfterDose"].write());
        SAME(useOf(again)["morningUntil"].write(), given["morningUntil"].write());
    }
    DataSet other; // as another project gets it
    CHECK(readFacts(other, facts));
    SAME(other.reading.unit, "level");
    SAME(other.column, "Mood");
    CHECK(other.reading.medication.unmarked == Unmarked::Taken && !other.reading.medication.byDose);
    CHECK(other.reading.kind == Kind::Mood && !other.reading.asYesNo);
    CHECK(other.reading.combine == Combine::Highest); // a start

    // Changing how one project combines a day, or leaving it out there, is for that project.
    set.reading.combine = Combine::Lowest;
    set.reading.kind = Kind::LeaveOut;
    SAME(factsOf(set, facts).write(), facts.write());
    DataSet left;
    CHECK(readFacts(left, factsOf(set, facts)));
    readUse(left, useOf(set));
    CHECK(left.reading.kind == Kind::LeaveOut && left.reading.combine == Combine::Lowest);
    // As something else it needs another way to combine.
    set.reading.kind = Kind::Number;
    SAME(factsOf(set, facts)["combine"].toText(), "lowest");
}

// Saving never drops what a newer app added.
static void newerProjects()
{
    const std::string newer = R"({"description":"Mine","main":"d","created":"2026-01-01T00:00:00",)"
        R"("city":{"name":"Oslo","latitude":59.5,"longitude":10.5,"zone":"Europe/Oslo"},)"
        R"("layers":["moonlight","daylight","tides"],"mayAskNasa":false,"weather":[],"goal":"Rest","plan":{"days":[1,null,2.5]}})";
    auto project = Project::from("p", "Old", *Json::read(newer));
    CHECK(project.has_value());
    SAME(project->settings().write(), newer);

    // What this app changes itself leaves the rest alone.
    project->layers.clear();
    const Json changed = project->settings();
    SAME(changed["layers"].write(), R"(["moonlight","tides"])");
    SAME(changed["description"].toText(), "Mine");
    SAME(changed["goal"].toText(), "Rest");
    SAME(changed["plan"].write(), R"({"days":[1,null,2.5]})");
    SAME(changed["city"]["zone"].toText(), "Europe/Oslo");
    project->layers = {Layer::Daylight};
    SAME(project->settings()["layers"].write(), R"(["moonlight","daylight","tides"])");
    // Another city does not get what was said about the old one.
    project->city = City{"Bergen", {60.5, 5.5}};
    SAME(project->settings()["city"]["zone"].type(), Json::Null);

    // The same goes for data, and for how it is shown.
    const std::string facts = R"({"unit":"","kind":"mood","combine":"average","low":1,"high":7,"decimalComma":false,)"
        R"("entry":"wheel","unmarked":"half","recipe":"How I felt"})";
    const std::string use = R"({"combine":"middle","yes":{"no":"Bad","hue":3},"groups":{"by":"month"},"color":"red"})";
    DataSet set;
    const Json savedFacts = *Json::read(facts);
    const Json savedUse = *Json::read(use);
    CHECK(readFacts(set, savedFacts));
    readUse(set, savedUse);
    const Json again = factsOf(set, savedFacts);
    for (const auto &name : savedFacts.names())
        SAME(again[name].write(), savedFacts[name].write());
    for (const char *name : {"yes", "groups", "color"})
        SAME(useOf(set)[name].write(), savedUse[name].write());
    // Something this app could misread is left alone.
    CHECK(!readFacts(set, *Json::read(R"({"kind":"picture","combine":"last"})")));

    // Everything this app writes is on its own lists of names.
    Project full{"p", "Full", "d1", "", readFile("Date,Mood\n2026-01-01,5\n").dataSets(),
                 City{"Oslo", {59.5, 10.5}}, {Layer::Daylight, Layer::Rain}, true,
                 {Weather{{59.5, 10.5}, {Day(1), Day(2)}, Day(3), "v2", {{Layer::Rain, {{Day(1), 4}}}}}}};
    const auto own = Project::from("p", "Full", full.settings());
    CHECK(own.has_value());
    SAME(own->others.items().size(), std::size_t(0));
    SAME(own->city->others.items().size(), std::size_t(0));
    SAME(own->weather[0].others.items().size(), std::size_t(0));
    SAME(own->weather[0].otherFigures.size(), std::size_t(0));
    DataSet mine;
    CHECK(readFacts(mine, factsOf(full.dataSets[0])));
    readUse(mine, useOf(full.dataSets[0]));
    SAME(mine.others.items().size(), std::size_t(0));
    SAME(mine.otherUse.items().size(), std::size_t(0));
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

int main()
{
    projects();
    dataLayers();
    dots();
    newerWeather();
    factsAndUse();
    newerProjects();
    library();
    return report();
}
