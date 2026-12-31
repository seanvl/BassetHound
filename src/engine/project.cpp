// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "project.h"

#include "spans.h"

#include "groups.h"
#include "json.h"
#include "text.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <set>

namespace basset {
namespace {
constexpr int FileFormat = 1; // raise it when an older app could misread the file

// These words are part of the saved file. Add to them, but never change them.
constexpr std::array<std::string_view, 6> KindWords{"mood", "number", "yes-no", "category", "note",
                                                    "leave-out"};
constexpr std::array<std::string_view, 6> EntryWords{"", "levels", "scale", "yes-no", "count", "span"};
// A medication is saved as a category with choices of its own, so that an app from before
// medications shows its doses as words instead of refusing the project.
constexpr std::string_view CategoryWord = "category";
constexpr std::array<std::string_view, 3> UnmarkedWords{"", "taken", "skipped"};
constexpr std::array<std::string_view, 3> ViewWords{"time", "yes-no", "groups"};
constexpr std::array<std::string_view, 6> CombineWords{"average", "total", "first", "last", "highest",
                                                       "lowest"};

// Comes before the id of a data set in the list of layers. Apps from before data sets
// could be layers leave such a word alone.
constexpr std::string_view DataPrefix = "data:";

// Every name that this app reads. All others are kept as they are, so a name that
// is missing here comes back after the app removes it.
const std::vector<std::string_view> ProjectNames{"format", "id", "name", "description", "main",
                                                 "created", "dataSets", "city", "layers", "mayAskNasa", "weather", "showDots", "view",
                                                 "yesRules"};
const std::vector<std::string_view> DataSetNames{"id", "name", "unit", "kind", "combine", "low", "high",
                                                 "decimalComma", "source", "column", "records",
                                                 "replaced", "medication", "aboutDay", "entry", "detail", "yes",
                                                 "groups", "loggedHere"};
const std::vector<std::string_view> MedicationNames{"is", "byDose", "unmarked"};
const std::vector<std::string_view> GroupNames{"name", "from"};
const std::vector<std::string_view> YesNames{"from", "below", "words", "yes", "no"};
const std::vector<std::string_view> CityNames{"name", "latitude", "longitude"};
const std::vector<std::string_view> WeatherNames{"latitude", "longitude", "first", "last", "asked",
                                                 "version", "figures"};

template<std::size_t Size>
int indexOf(const std::array<std::string_view, Size> &words, const std::string &word)
{
    const auto it = std::find(words.begin(), words.end(), word);
    return it == words.end() ? -1 : static_cast<int>(it - words.begin());
}

Json toJson(const std::vector<Record> &from)
{
    Json records = Json::list();
    for (const Record &record : from) {
        Json pair = Json::list();
        pair.add(record.when.toString());
        pair.add(record.text);
        records.add(std::move(pair));
    }
    return records;
}

Json toJson(const YesRule &rule)
{
    Json json = Json::object();
    if (rule.from)
        json.set("from", *rule.from);
    if (rule.below)
        json.set("below", true);
    if (!rule.words.empty()) {
        Json words = Json::list();
        for (const std::string &word : rule.words)
            words.add(word);
        json.set("words", std::move(words));
    }
    if (!rule.yes.empty())
        json.set("yes", rule.yes);
    if (!rule.no.empty())
        json.set("no", rule.no);
    json.addMissing(rule.others);
    return json;
}

YesRule ruleFrom(const Json &json)
{
    YesRule rule;
    if (json["from"].type() == Json::Number)
        rule.from = json["from"].toNumber();
    rule.below = json["below"].toBool();
    for (const Json &word : json["words"].items())
        rule.words.push_back(word.toText());
    rule.yes = json["yes"].toText();
    rule.no = json["no"].toText();
    rule.others = json.except(YesNames);
    return rule;
}

// Nothing for something that is no medication, and never was.
std::optional<Json> medicationJson(const Reading &reading)
{
    const MedicationChoices &choices = reading.medication;
    const bool is = reading.kind == Kind::Medication;
    if (!is && !choices.byDose && choices.unmarked == Unmarked::Unknown && choices.others.items().empty())
        return std::nullopt;
    Json json = Json::object();
    json.set("is", is);
    if (choices.byDose)
        json.set("byDose", *choices.byDose);
    if (choices.unmarked != Unmarked::Unknown)
        json.set("unmarked", std::string(UnmarkedWords[static_cast<std::size_t>(choices.unmarked)]));
    json.addMissing(choices.others);
    return json;
}

Json toJson(const std::vector<MoodGroup> &groups)
{
    Json list = Json::list();
    for (const MoodGroup &group : groups) {
        Json json = Json::object();
        json.set("name", group.name);
        json.set("from", group.from);
        json.addMissing(group.others);
        list.add(std::move(json));
    }
    return list;
}

// None if they don't make sense together.
std::vector<MoodGroup> groupsFrom(const Json &json)
{
    std::vector<MoodGroup> groups;
    for (const Json &item : json.items()) {
        const double from = item["from"].toNumber();
        if (item["from"].type() != Json::Number || from < -3 || from > 3 || from != static_cast<int>(from))
            return {};
        groups.push_back({item["name"].toText(), static_cast<int>(from), item.except(GroupNames)});
    }
    return areWhole(groups) ? groups : std::vector<MoodGroup>();
}

// Keeps a word that only a newer app knows. It is written back unless this app has a
// word of its own to put there.
void keepUnknown(Json &others, const Json &json, const char *name)
{
    if (json[name].type() == Json::Null)
        return;
    if (others.type() != Json::Object)
        others = Json::object();
    others.set(name, json[name]);
}

Json toJson(const DataSet &set)
{
    Json json = Json::object();
    json.set("id", set.id);
    json.set("name", set.reading.name);
    json.set("unit", set.reading.unit);
    // Shown as yes or no is saved as a yes or no with a detail, as it was before that was
    // only a way to look at it.
    const bool asYesNo = set.reading.asYesNo && set.reading.canBeCharted();
    json.set("kind", std::string(set.reading.kind == Kind::Medication ? CategoryWord
                                     : KindWords[static_cast<std::size_t>(asYesNo ? Kind::YesNo : set.reading.kind)]));
    if (auto medication = medicationJson(set.reading))
        json.set("medication", std::move(*medication));
    json.set("combine", std::string(CombineWords[static_cast<std::size_t>(set.reading.combine)]));
    json.set("low", set.reading.low);
    json.set("high", set.reading.high);
    json.set("decimalComma", set.reading.decimalComma);
    if (set.reading.entry != Entry::Plain)
        json.set("entry", std::string(EntryWords[static_cast<std::size_t>(set.reading.entry)]));
    if (asYesNo)
        json.set("detail", std::string(KindWords[static_cast<std::size_t>(set.reading.kind)]));
    if (!set.reading.yes.isEmpty())
        json.set("yes", toJson(set.reading.yes));
    if (!set.reading.groups.empty())
        json.set("groups", toJson(set.reading.groups));
    json.set("source", set.source);
    if (!set.column.empty())
        json.set("column", set.column);
    json.set("records", toJson(set.records));
    std::vector<Record> here;
    std::copy_if(set.records.begin(), set.records.end(), std::back_inserter(here),
                 [](const Record &record) { return record.here; });
    if (!here.empty())
        json.set("loggedHere", toJson(here));
    if (!set.replaced.empty())
        json.set("replaced", toJson(set.replaced));
    if (!set.aboutDay.empty()) {
        Json times = Json::list();
        for (const When &when : set.aboutDay)
            times.add(when.toString());
        json.set("aboutDay", std::move(times));
    }
    json.addMissing(set.others);
    return json;
}

// False if any of them is damaged.
bool readRecords(const Json &json, std::vector<Record> &records)
{
    for (const Json &pair : json.items()) {
        const auto when = readWhen(pair.at(0).toText(), DateOrder::MonthFirst);
        // There is no place to keep more than a time and a value.
        if (when.result != WhenReading::Read || pair.at(1).type() != Json::Text || pair.items().size() != 2)
            return false;
        records.push_back({when.when, pair.at(1).toText()});
    }
    return true;
}

// Marks what was logged by hand. False if the list is damaged.
bool markHere(DataSet &set, const Json &json)
{
    std::vector<Record> here;
    if (!readRecords(json, here))
        return false;
    std::set<std::pair<When, std::string>> marked;
    for (const Record &record : here)
        marked.emplace(record.when, record.text);
    for (Record &record : set.records) {
        record.here = marked.count({record.when, record.text}) > 0;
        // Apple Health only has numbers for moods. Earlier versions did not write down
        // which entries were made here.
        if (set.source == "Apple Health" && set.reading.kind == Kind::Mood && !set.reading.number(record.text))
            record.here = true;
    }
    return true;
}

std::optional<DataSet> dataSetFrom(const Json &json)
{
    const int kind = indexOf(KindWords, json["kind"].toText());
    const int combine = indexOf(CombineWords, json["combine"].toText());
    DataSet set;
    set.id = json["id"].toText();
    if (kind < 0 || combine < 0 || set.id.empty() || json["records"].type() != Json::List)
        return std::nullopt;
    set.reading.name = json["name"].toText();
    set.reading.unit = json["unit"].toText();
    set.reading.kind = static_cast<Kind>(kind);
    set.reading.combine = static_cast<Combine>(combine);
    set.reading.low = json["low"].toNumber(-1);
    set.reading.high = json["high"].toNumber(1);
    set.reading.decimalComma = json["decimalComma"].toBool();
    set.source = json["source"].toText();
    set.column = json["column"].toText();
    if (!readRecords(json["records"], set.records) || !readRecords(json["replaced"], set.replaced))
        return std::nullopt;
    set.others = json.except(DataSetNames);
    for (const Json &time : json["aboutDay"].items()) {
        const auto when = readWhen(time.toText(), DateOrder::MonthFirst);
        if (when.result != WhenReading::Read)
            return std::nullopt;
        set.aboutDay.push_back(when.when);
    }
    if (const Json &medication = json["medication"]; medication.type() == Json::Object) {
        if (medication["is"].toBool() && set.reading.kind == Kind::Category)
            set.reading.kind = Kind::Medication;
        MedicationChoices &choices = set.reading.medication;
        choices.others = medication.except(MedicationNames);
        if (medication["byDose"].type() == Json::Bool)
            choices.byDose = medication["byDose"].toBool();
        if (const int unmarked = indexOf(UnmarkedWords, medication["unmarked"].toText()); unmarked >= 0)
            choices.unmarked = static_cast<Unmarked>(unmarked);
        else
            keepUnknown(choices.others, medication, "unmarked");
    } else {
        keepUnknown(set.others, json, "medication");
    }
    if (const int entry = indexOf(EntryWords, json["entry"].toText()); entry >= 0)
        set.reading.entry = static_cast<Entry>(entry);
    else
        keepUnknown(set.others, json, "entry");
    const int detail = indexOf(KindWords, json["detail"].toText());
    if (set.reading.kind == Kind::YesNo && (detail == static_cast<int>(Kind::Mood) || detail == static_cast<int>(Kind::Number))) {
        set.reading.kind = static_cast<Kind>(detail);
        set.reading.asYesNo = true;
        // Before this was saved, a mood shown as yes or no was also logged as one.
        if (set.reading.kind == Kind::Mood && set.source.empty() && set.reading.entry == Entry::Plain)
            set.reading.entry = Entry::YesNo;
    } else if (detail < 0) {
        keepUnknown(set.others, json, "detail");
    }
    if (!markHere(set, json["loggedHere"]))
        return std::nullopt;
    if (json["yes"].type() == Json::Object)
        set.reading.yes = ruleFrom(json["yes"]);
    else
        keepUnknown(set.others, json, "yes");
    set.reading.groups = groupsFrom(json["groups"]);
    if (set.reading.groups.empty())
        keepUnknown(set.others, json, "groups");
    return set;
}

Json toJson(const Weather &weather)
{
    Json json = Json::object();
    json.set("latitude", weather.place.latitude);
    json.set("longitude", weather.place.longitude);
    json.set("first", weather.days.first.toString());
    json.set("last", weather.days.last.toString());
    json.set("asked", weather.asked.toString());
    json.set("version", weather.version);
    // A list with a place for every day is much smaller than naming each day.
    Json figures = Json::object();
    for (const auto &[layer, values] : weather.figures) {
        Json list = Json::list();
        for (int day = weather.days.first.number(); day <= weather.days.last.number(); ++day) {
            const auto it = values.find(Day(day));
            list.add(it == values.end() ? Json() : Json(it->second));
        }
        figures.set(std::string(layerKey(layer)), std::move(list));
    }
    // A newer app's figures are moved along when there are more days now.
    for (const auto &[name, values] : weather.otherFigures) {
        Json list = Json::list();
        for (int day = weather.days.first.number(); day <= weather.days.last.number(); ++day) {
            const auto it = values.find(Day(day));
            list.add(it == values.end() ? Json() : it->second);
        }
        figures.set(name, std::move(list));
    }
    json.set("figures", std::move(figures));
    json.addMissing(weather.others);
    return json;
}

// Nothing if there is something in it that this app has no way to keep.
std::optional<Weather> weatherFrom(const Json &json)
{
    const auto day = [&](std::string_view name) {
        return readWhen(json[name].toText(), DateOrder::MonthFirst);
    };
    const auto first = day("first");
    const auto last = day("last");
    const auto asked = day("asked");
    for (const auto &reading : {first, last, asked}) {
        if (reading.result != WhenReading::Read)
            return std::nullopt;
    }
    Weather weather{{json["latitude"].toNumber(), json["longitude"].toNumber()},
                    {first.when.day, last.when.day}, asked.when.day, json["version"].toText(), {},
                    {}, json.except(WeatherNames)};
    const Json &figures = json["figures"];
    const auto days = static_cast<std::size_t>(std::max(0, last.when.day.number() - first.when.day.number() + 1));
    for (std::size_t i = 0; i < figures.items().size(); ++i) {
        const Json &list = figures.at(i);
        if (list.type() != Json::List || list.items().size() != days)
            return std::nullopt;
        const auto layer = layerFromKey(figures.names()[i]);
        for (std::size_t place = 0; place < days; ++place) {
            const Json &value = list.at(place);
            const Day date(first.when.day.number() + static_cast<int>(place));
            if (!layer) {
                weather.otherFigures[figures.names()[i]][date] = value;
            } else {
                DailyValues &values = weather.figures[*layer];
                if (value.type() == Json::Number)
                    values[date] = value.toNumber();
                else if (value.type() != Json::Null)
                    return std::nullopt;
            }
        }
    }
    return weather;
}
}

std::string itemKey(const ChartItem &item)
{
    if (const auto *id = std::get_if<std::string>(&item))
        return std::string(DataPrefix) + *id;
    return std::string(layerKey(std::get<Layer>(item)));
}

std::optional<ChartItem> itemFromKey(std::string_view key)
{
    if (startsWith(key, DataPrefix) && key.size() > DataPrefix.size())
        return ChartItem(std::string(key.substr(DataPrefix.size())));
    if (const auto layer = layerFromKey(key))
        return ChartItem(*layer);
    return std::nullopt;
}

bool isWeather(const ChartItem &item)
{
    const auto *layer = std::get_if<Layer>(&item);
    return layer && isWeather(*layer);
}

bool Project::shows(const ChartItem &item) const
{
    return std::find(layers.begin(), layers.end(), item) != layers.end();
}

bool Project::canShow(const ChartItem &item) const
{
    const auto *id = std::get_if<std::string>(&item);
    if (!id)
        return true;
    const DataSet *set = find(*id);
    return set && set != mainMeasure() && set->reading.kind != Kind::Note && set->reading.kind != Kind::LeaveOut;
}

std::vector<ChartItem> Project::shownLayers() const
{
    std::vector<ChartItem> shown;
    std::copy_if(layers.begin(), layers.end(), std::back_inserter(shown),
                 [this](const ChartItem &item) { return canShow(item); });
    return shown;
}

const DataSet *Project::find(std::string_view dataSet) const
{
    const auto it = std::find_if(dataSets.begin(), dataSets.end(),
                                 [&](const DataSet &set) { return set.id == dataSet; });
    return it == dataSets.end() ? nullptr : &*it;
}

std::optional<DayRange> Project::recordedDays() const
{
    std::optional<DayRange> days;
    for (const DataSet &set : dataSets) {
        if (set.records.empty())
            continue;
        const Day first = set.records.front().when.day;
        Day last = set.records.back().when.day;
        for (std::size_t i = 0; holdsSpans(set) && i < set.records.size(); ++i)
            last = std::max(last, spanEnd(set.records[i], last).value_or(last));
        days = days ? DayRange{std::min(days->first, first), std::max(days->last, last)}
                    : DayRange{first, last};
    }
    return days;
}

Reading chartReading(const DataSet &set)
{
    const Reading &reading = set.reading;
    if (!reading.canBeCharted())
        return reading;
    const auto &records = set.records;
    const bool hasScale = std::any_of(records.begin(), records.end(),
                                      [&](const Record &record) { return reading.value(record.text).has_value(); });
    const bool hasAnswers = std::any_of(records.begin(), records.end(),
                                        [](const Record &record) { return readYesNoWord(record.text).has_value(); });
    return hasAnswers && !hasScale ? reading.asAnswers() : reading;
}

Reading layerReading(const DataSet &set)
{
    return set.reading.asYesNo ? set.reading.asAnswers() : chartReading(set);
}

const DataSet *Project::mainMeasure() const
{
    const DataSet *first = nullptr;
    for (const DataSet &set : dataSets) {
        if (!set.reading.canBeMain())
            continue;
        if (set.id == mainSet)
            return &set;
        if (!first || set.reading.mainRank() < first->reading.mainRank())
            first = &set;
    }
    return first;
}

View Project::shownView() const
{
    const DataSet *set = mainMeasure();
    if (!set)
        return View::OverTime;
    const bool fits = view && (*view != View::Groups || (set->reading.isAboutMood() && !set->reading.groups.empty()));
    return fits ? *view : set->reading.kind == Kind::YesNo || set->reading.asYesNo ? View::YesNo : View::OverTime;
}

std::string Project::write() const
{
    Json sets = Json::list();
    for (const DataSet &set : dataSets)
        sets.add(toJson(set));
    Json json = Json::object();
    json.set("format", FileFormat);
    json.set("id", id);
    json.set("name", name);
    json.set("description", description);
    json.set("main", mainSet);
    json.set("created", created);
    json.set("dataSets", std::move(sets));
    if (city) {
        Json place = Json::object();
        place.set("name", city->name);
        place.set("latitude", city->place.latitude);
        place.set("longitude", city->place.longitude);
        place.addMissing(city->others);
        json.set("city", std::move(place));
    }
    // A layer of a newer app keeps its place before the one that followed it.
    std::vector<std::pair<Json, std::optional<ChartItem>>> unknown;
    std::optional<ChartItem> next;
    for (auto saved = savedLayers.rbegin(); saved != savedLayers.rend(); ++saved) {
        if (const auto item = itemFromKey(saved->toText()); !item)
            unknown.emplace_back(*saved, next);
        else if (shows(*item))
            next = item;
    }
    std::reverse(unknown.begin(), unknown.end());
    Json shown = Json::list();
    const auto addUnknown = [&](const std::optional<ChartItem> &before) {
        for (const auto &[layer, following] : unknown) {
            if (following == before)
                shown.add(layer);
        }
    };
    for (const ChartItem &item : layers) {
        addUnknown(item);
        shown.add(itemKey(item));
    }
    addUnknown(std::nullopt);
    json.set("layers", std::move(shown));
    json.set("mayAskNasa", mayAskNasa);
    Json places = Json::list();
    for (const Weather &saved : weather)
        places.add(toJson(saved));
    json.set("weather", std::move(places));
    if (showDots)
        json.set("showDots", true);
    if (view)
        json.set("view", std::string(ViewWords[static_cast<std::size_t>(*view)]));
    Json rules = Json::object();
    for (const auto &[layer, rule] : yesRules) {
        if (!rule.isEmpty())
            rules.set(std::string(layerKey(layer)), toJson(rule));
    }
    for (const auto &[layer, rule] : otherRules)
        rules.set(layer, rule);
    if (!rules.items().empty())
        json.set("yesRules", std::move(rules));
    json.addMissing(others);
    return json.write();
}

std::optional<Project> Project::read(std::string_view text)
{
    const auto json = Json::read(text);
    if (!json)
        return std::nullopt;
    const double format = (*json)["format"].toNumber();
    Project project;
    project.id = (*json)["id"].toText();
    project.name = (*json)["name"].toText();
    project.mainSet = (*json)["main"].toText();
    project.created = (*json)["created"].toText();
    project.mayAskNasa = (*json)["mayAskNasa"].toBool();
    project.showDots = (*json)["showDots"].toBool();
    if (format < 1 || format > FileFormat || project.id.empty())
        return std::nullopt;
    for (const Json &item : (*json)["dataSets"].items()) {
        auto set = dataSetFrom(item);
        if (!set)
            return std::nullopt;
        project.dataSets.push_back(std::move(*set));
    }
    project.description = (*json)["description"].toText();
    const Json &city = (*json)["city"];
    if (city.type() == Json::Object)
        project.city = City{city["name"].toText(), {city["latitude"].toNumber(), city["longitude"].toNumber()},
                            city.except(CityNames)};
    for (const Json &item : (*json)["layers"].items()) {
        project.savedLayers.push_back(item);
        const auto layer = itemFromKey(item.toText());
        if (layer && !project.shows(*layer))
            project.layers.push_back(*layer);
    }
    // The first builds with weather saved a single place without a list.
    Json places = (*json)["weather"];
    if (places.type() == Json::Object) {
        Json list = Json::list();
        list.add(places);
        places = std::move(list);
    }
    if (places.type() != Json::Null && places.type() != Json::List)
        return std::nullopt;
    for (const Json &item : places.items()) {
        auto weather = weatherFrom(item);
        if (!weather)
            return std::nullopt;
        project.weather.push_back(std::move(*weather));
    }
    project.others = json->except(ProjectNames);
    if (const int view = indexOf(ViewWords, (*json)["view"].toText()); view >= 0)
        project.view = static_cast<View>(view);
    else
        keepUnknown(project.others, *json, "view");
    const Json &rules = (*json)["yesRules"];
    for (std::size_t i = 0; i < rules.names().size(); ++i) {
        const std::string &name = rules.names()[i];
        if (const auto layer = layerFromKey(name))
            project.yesRules[*layer] = ruleFrom(rules.at(i));
        else
            project.otherRules.emplace_back(name, rules.at(i));
    }
    return project;
}

}
