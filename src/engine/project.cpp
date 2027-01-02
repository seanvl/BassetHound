// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "project.h"

#include "spans.h"

#include "groups.h"
#include "json.h"
#include "medication.h"
#include "text.h"
#include "yesno.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <set>

namespace basset {
namespace {
// These words are part of what is saved. Add to them, but never change them.
constexpr std::array<std::string_view, 7> KindWords{"mood", "number", "yes-no", "category", "note",
                                                    "leave-out", "medication"};
constexpr std::array<std::string_view, 6> EntryWords{"", "levels", "scale", "yes-no", "count", "span"};
constexpr std::array<std::string_view, 3> UnmarkedWords{"", "taken", "skipped"};
constexpr std::array<std::string_view, 3> ViewWords{"time", "yes-no", "groups"};
constexpr std::array<std::string_view, 6> CombineWords{"average", "total", "first", "last", "highest",
                                                       "lowest"};

// Comes before the id of a data set in the list of layers.
constexpr std::string_view DataPrefix = "data:";

// Every name that this app reads. All others are kept as they are, so a name that
// is missing here comes back after the app removes it.
const std::vector<std::string_view> ProjectNames{"description", "main", "created", "city", "layers",
                                                 "mayAskNasa", "weather", "showDots", "view", "yesRules",
                                                 "recipes"};
const std::vector<std::string_view> FactNames{"unit", "kind", "combine", "low", "high", "decimalComma",
                                              "entry", "column", "unmarked", "planned", "asNeeded", "archived"};
const std::vector<std::string_view> UseNames{"combine", "asYesNo", "yes", "groups", "byDose", "leftOut",
                                             "hoursAfterDose", "morningUntil"};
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

// Planned days as stretches: the first one, the last one, and how many days apart they are. That
// is much shorter than naming each day.
Json plannedJson(const std::vector<Day> &due)
{
    Json list = Json::list();
    for (std::size_t i = 0; i < due.size();) {
        const int apart = i + 1 < due.size() ? due[i + 1].number() - due[i].number() : 1;
        std::size_t last = i;
        while (last + 1 < due.size() && due[last + 1].number() - due[last].number() == apart)
            ++last;
        Json stretch = Json::list();
        stretch.add(due[i].toString());
        stretch.add(due[last].toString());
        stretch.add(apart);
        list.add(std::move(stretch));
        i = last + 1;
    }
    return list;
}

// Nothing if there is anything in it that this app can't read.
std::optional<std::vector<Day>> plannedFrom(const Json &json)
{
    constexpr int Longest = 100 * 366; // days, so that a damaged file can't fill the memory
    std::vector<Day> due;
    if (json.type() != Json::List)
        return std::nullopt;
    for (const Json &stretch : json.items()) {
        if (stretch.type() != Json::List || stretch.items().size() != 3)
            return std::nullopt;
        const auto first = readWhen(stretch.at(0).toText(), DateOrder::MonthFirst);
        const auto last = readWhen(stretch.at(1).toText(), DateOrder::MonthFirst);
        const double apart = stretch.at(2).toNumber();
        if (first.result != WhenReading::Read || last.result != WhenReading::Read || last.when.day < first.when.day
            || (!due.empty() && !(due.back() < first.when.day)) || !(apart >= 1 && apart <= Longest)
            || apart != static_cast<int>(apart) || last.when.day.number() - first.when.day.number() > Longest)
            return std::nullopt;
        for (int day = first.when.day.number(); day <= last.when.day.number(); day += static_cast<int>(apart))
            due.push_back(Day(day));
    }
    return due;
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

template<std::size_t Size, typename Value>
Json word(const std::array<std::string_view, Size> &words, Value value)
{
    return Json(std::string(words[static_cast<std::size_t>(value)]));
}
}

Json factsOf(const DataSet &set, const Json &before)
{
    const Reading &reading = set.reading;
    Json json = Json::object();
    json.set("unit", reading.unit);
    const bool keepsKind = reading.kind == Kind::LeaveOut && before["kind"].type() == Json::Text;
    json.set("kind", keepsKind ? before["kind"] : word(KindWords, reading.kind));
    // It means something else now, so the suggestion has to go with that.
    const bool isNew = json["kind"].toText() != before["kind"].toText()
        || word(EntryWords, reading.entry).toText() != before["entry"].toText();
    json.set("combine", isNew && !keepsKind ? word(CombineWords, reading.combine) : before["combine"]);
    json.set("low", reading.low);
    json.set("high", reading.high);
    json.set("decimalComma", reading.decimalComma);
    if (reading.entry != Entry::Plain)
        json.set("entry", word(EntryWords, reading.entry));
    if (!set.column.empty())
        json.set("column", set.column);
    if (reading.medication.unmarked != Unmarked::Unknown)
        json.set("unmarked", word(UnmarkedWords, reading.medication.unmarked));
    const DosePlan &plan = reading.medication.plan;
    if (!plan.due.empty())
        json.set("planned", plannedJson(plan.due));
    if (plan.asNeeded)
        json.set("asNeeded", true);
    if (plan.archived)
        json.set("archived", true);
    json.addMissing(set.others);
    return json;
}

bool readFacts(DataSet &set, const Json &facts)
{
    const int kind = indexOf(KindWords, facts["kind"].toText());
    const int combine = indexOf(CombineWords, facts["combine"].toText());
    if (kind < 0 || combine < 0)
        return false;
    Reading &reading = set.reading;
    reading.unit = facts["unit"].toText();
    reading.kind = static_cast<Kind>(kind);
    reading.combine = static_cast<Combine>(combine);
    reading.low = facts["low"].toNumber(-1);
    reading.high = facts["high"].toNumber(1);
    reading.decimalComma = facts["decimalComma"].toBool();
    set.column = facts["column"].toText();
    set.others = facts.except(FactNames);
    const int entry = indexOf(EntryWords, facts["entry"].toText());
    reading.entry = static_cast<Entry>(std::max(entry, 0));
    if (entry < 0)
        keepUnknown(set.others, facts, "entry");
    const int unmarked = indexOf(UnmarkedWords, facts["unmarked"].toText());
    reading.medication.unmarked = static_cast<Unmarked>(std::max(unmarked, 0));
    if (unmarked < 0)
        keepUnknown(set.others, facts, "unmarked");
    reading.medication.plan = {{}, facts["asNeeded"].toBool(), facts["archived"].toBool()};
    if (auto due = plannedFrom(facts["planned"]))
        reading.medication.plan.due = std::move(*due);
    else
        keepUnknown(set.others, facts, "planned");
    return true;
}

Json useOf(const DataSet &set)
{
    const Reading &reading = set.reading;
    Json json = Json::object();
    json.set("combine", word(CombineWords, reading.combine));
    if (reading.asYesNo)
        json.set("asYesNo", true);
    if (!reading.yes.isEmpty())
        json.set("yes", toJson(reading.yes));
    if (!reading.groups.empty())
        json.set("groups", toJson(reading.groups));
    if (reading.medication.byDose)
        json.set("byDose", *reading.medication.byDose);
    if (reading.medication.after.hours != AfterChoices().hours)
        json.set("hoursAfterDose", reading.medication.after.hours);
    if (reading.medication.after.morningUntil != AfterChoices().morningUntil)
        json.set("morningUntil", reading.medication.after.morningUntil);
    if (reading.kind == Kind::LeaveOut)
        json.set("leftOut", true);
    json.addMissing(set.otherUse);
    return json;
}

void readUse(DataSet &set, const Json &use)
{
    Reading &reading = set.reading;
    set.otherUse = use.except(UseNames);
    if (const int combine = indexOf(CombineWords, use["combine"].toText()); combine >= 0)
        reading.combine = static_cast<Combine>(combine);
    else
        keepUnknown(set.otherUse, use, "combine");
    reading.asYesNo = use["asYesNo"].toBool() && reading.canBeCharted();
    if (use["yes"].type() == Json::Object)
        reading.yes = ruleFrom(use["yes"]);
    else
        keepUnknown(set.otherUse, use, "yes");
    reading.groups = groupsFrom(use["groups"]);
    if (reading.groups.empty())
        keepUnknown(set.otherUse, use, "groups");
    AfterChoices &after = reading.medication.after;
    after = {};
    if (const Json &hours = use["hoursAfterDose"]; hours.type() == Json::Number && AfterChoices::isHours(hours.toNumber()))
        after.hours = static_cast<int>(hours.toNumber());
    else
        keepUnknown(set.otherUse, use, "hoursAfterDose");
    if (const Json &hour = use["morningUntil"]; hour.type() == Json::Number && AfterChoices::isMorningUntil(hour.toNumber()))
        after.morningUntil = static_cast<int>(hour.toNumber());
    else
        keepUnknown(set.otherUse, use, "morningUntil");
    if (use["byDose"].type() == Json::Bool)
        reading.medication.byDose = use["byDose"].toBool();
    if (use["leftOut"].toBool()) {
        if (reading.kind != Kind::LeaveOut)
            reading.keptKind = reading.kind;
        reading.kind = Kind::LeaveOut;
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

bool Project::canBringBack(const ChartItem &item) const
{
    const auto *id = std::get_if<std::string>(&item);
    const DataSet *set = id ? find(*id) : nullptr;
    return set && set->reading.kind == Kind::LeaveOut && set->reading.keptKind
        && *set->reading.keptKind != Kind::Note && *set->reading.keptKind != Kind::LeaveOut;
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

const Memory *Project::findMemory(std::string_view id) const
{
    const auto it = std::find_if(memories.begin(), memories.end(), [&](const Memory &memory) { return memory.id == id; });
    return it == memories.end() ? nullptr : &*it;
}

std::optional<DayRange> Project::recordedDays() const
{
    std::optional<DayRange> days;
    for (const DataSet &set : dataSets) {
        if (set.shown().empty())
            continue;
        const Day first = set.shown().front().when.day;
        Day last = set.shown().back().when.day;
        for (std::size_t i = 0; holdsSpans(set) && i < set.shown().size(); ++i)
            last = std::max(last, spanEnd(set.shown()[i], last).value_or(last));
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
    const auto &records = set.shown();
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

// The unit that all doses have. Nothing when one is not known, or has several or another one.
static std::optional<std::string> unitOf(const Course &course)
{
    std::optional<std::string> unit;
    for (const Amounts &amounts : course.doses) {
        if (amounts.size() != 1 || (unit && *unit != amounts.begin()->first))
            return std::nullopt;
        unit = amounts.begin()->first;
    }
    return unit;
}

Reading measureReading(const DataSet &set)
{
    Reading reading = chartReading(set);
    if (reading.kind == Kind::Medication) {
        const Course course = courseOf(set.shown(), reading);
        const auto unit = unitOf(course);
        const bool isAmount = reading.medication.byDose.value_or(false) && course.doses.size() > 1 && unit;
        reading.kind = isAmount ? Kind::Number : Kind::YesNo;
        reading.detail = Kind::Medication;
        reading.unit = isAmount ? *unit : std::string();
    } else if (reading.kind == Kind::Category) {
        reading.yes = settled(reading, set.shown());
        if (reading.yes.yes.empty()) {
            for (const std::string &word : reading.yes.words)
                reading.yes.yes += (reading.yes.yes.empty() ? "" : ", ") + word;
        }
        reading.kind = Kind::YesNo;
        reading.detail = Kind::Category;
    }
    return reading;
}

static DailyValues amountsOf(const Course &course, const DailyValues &taken)
{
    DailyValues amounts;
    for (const auto &[day, isTaken] : taken) {
        const auto it = course.days.find(day);
        if (it != course.days.end() && it->second.taken > 0) {
            if (!it->second.amounts.empty()) // otherwise nobody knows how much it was
                amounts[day] = it->second.amounts.begin()->second;
        } else if (isTaken == 0) {
            amounts[day] = 0;
        } else if (const auto dose = course.doseOn(day)) {
            amounts[day] = course.doses[*dose].begin()->second;
        }
    }
    return amounts;
}

DailyValues measureDays(const Project &project, const DataSet &set, const Reading &reading)
{
    const DayRange all = project.recordedDays().value_or(DayRange{});
    if (set.reading.kind == Kind::Medication) {
        const Course course = courseOf(set.shown(), set.reading);
        if (course.days.empty())
            return {};
        const DailyValues taken = takenDays(course, all.first, all.last);
        return reading.kind == Kind::Number ? amountsOf(course, taken) : taken;
    }
    if (holdsSpans(set))
        return set.shown().empty() ? DailyValues() : spanDays(set.shown(), all.first, all.last);
    if (set.reading.kind == Kind::Category) {
        DailyValues days;
        for (const auto &[day, isYes] : yesDays(set.shown(), set.reading))
            days[day] = isYes ? 1 : 0;
        return days;
    }
    return daily(set.shown(), reading);
}

const DataSet *Project::mainMeasure() const
{
    const DataSet *first = nullptr;
    for (const DataSet &set : dataSets) {
        if (set.id == mainSet && set.reading.canBeChosen())
            return &set;
        if (!set.reading.canBeMain())
            continue;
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
    return fits ? *view : set->reading.asYesNo || (!set->reading.canBeCharted() && measureReading(*set).kind == Kind::YesNo) ? View::YesNo : View::OverTime;
}

Json Project::settings() const
{
    Json json = Json::object();
    json.set("description", description);
    json.set("main", mainSet);
    json.set("created", created);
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
    if (!recipes.empty()) {
        Json own = Json::list();
        for (const Json &recipe : recipes)
            own.add(recipe);
        json.set("recipes", std::move(own));
    }
    json.addMissing(others);
    return json;
}

std::optional<Project> Project::from(std::string id, std::string name, const Json &settings)
{
    Project project;
    project.id = std::move(id);
    project.name = std::move(name);
    project.mainSet = settings["main"].toText();
    project.created = settings["created"].toText();
    project.mayAskNasa = settings["mayAskNasa"].toBool();
    project.showDots = settings["showDots"].toBool();
    project.description = settings["description"].toText();
    const Json &city = settings["city"];
    if (city.type() == Json::Object)
        project.city = City{city["name"].toText(), {city["latitude"].toNumber(), city["longitude"].toNumber()},
                            city.except(CityNames)};
    for (const Json &item : settings["layers"].items()) {
        project.savedLayers.push_back(item);
        const auto layer = itemFromKey(item.toText());
        if (layer && !project.shows(*layer))
            project.layers.push_back(*layer);
    }
    const Json &places = settings["weather"];
    if (places.type() != Json::Null && places.type() != Json::List)
        return std::nullopt;
    for (const Json &item : places.items()) {
        auto weather = weatherFrom(item);
        if (!weather)
            return std::nullopt;
        project.weather.push_back(std::move(*weather));
    }
    project.others = settings.except(ProjectNames);
    if (const int view = indexOf(ViewWords, settings["view"].toText()); view >= 0)
        project.view = static_cast<View>(view);
    else
        keepUnknown(project.others, settings, "view");
    for (const Json &recipe : settings["recipes"].items())
        project.recipes.push_back(recipe);
    const Json &rules = settings["yesRules"];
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
