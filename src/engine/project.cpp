// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "project.h"

#include "json.h"

#include <algorithm>
#include <array>

namespace basset {
namespace {
constexpr int FileFormat = 1; // raise it when an older app could misread the file

// These words are part of the saved file. Add to them, but never change them.
constexpr std::array<std::string_view, 6> KindWords{"mood", "number", "yes-no", "category", "note",
                                                    "leave-out"};
constexpr std::array<std::string_view, 6> CombineWords{"average", "total", "first", "last", "highest",
                                                       "lowest"};

template<std::size_t Size>
int indexOf(const std::array<std::string_view, Size> &words, const std::string &word)
{
    const auto it = std::find(words.begin(), words.end(), word);
    return it == words.end() ? -1 : static_cast<int>(it - words.begin());
}

Json toJson(const DataSet &set)
{
    Json records = Json::list();
    for (const Record &record : set.records) {
        Json pair = Json::list();
        pair.add(record.when.toString());
        pair.add(record.text);
        records.add(std::move(pair));
    }
    Json json = Json::object();
    json.set("id", set.id);
    json.set("name", set.reading.name);
    json.set("unit", set.reading.unit);
    json.set("kind", std::string(KindWords[static_cast<std::size_t>(set.reading.kind)]));
    json.set("combine", std::string(CombineWords[static_cast<std::size_t>(set.reading.combine)]));
    json.set("low", set.reading.low);
    json.set("high", set.reading.high);
    json.set("decimalComma", set.reading.decimalComma);
    json.set("source", set.source);
    json.set("records", std::move(records));
    return json;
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
    for (const Json &pair : json["records"].items()) {
        const auto when = readWhen(pair.at(0).toText(), DateOrder::MonthFirst);
        if (when.result != WhenReading::Read || pair.at(1).type() != Json::Text)
            return std::nullopt;
        set.records.push_back({when.when, pair.at(1).toText()});
    }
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
    json.set("figures", std::move(figures));
    return json;
}

// Nothing if it is damaged: the app can look it up again.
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
                    {first.when.day, last.when.day}, asked.when.day, json["version"].toText(), {}};
    const Json &figures = json["figures"];
    for (std::size_t i = 0; i < figures.items().size(); ++i) {
        const auto layer = layerFromKey(figures.names()[i]);
        if (!layer)
            continue;
        DailyValues &values = weather.figures[*layer];
        int number = weather.days.first.number();
        for (const Json &value : figures.at(i).items()) {
            if (value.type() == Json::Number)
                values[Day(number)] = value.toNumber();
            ++number;
        }
    }
    return weather;
}
}

bool Project::shows(Layer layer) const
{
    return std::find(layers.begin(), layers.end(), layer) != layers.end();
}

std::optional<DayRange> Project::recordedDays() const
{
    std::optional<DayRange> days;
    for (const DataSet &set : dataSets) {
        if (set.records.empty())
            continue;
        const Day first = set.records.front().when.day;
        const Day last = set.records.back().when.day;
        days = days ? DayRange{std::min(days->first, first), std::max(days->last, last)}
                    : DayRange{first, last};
    }
    return days;
}

const DataSet *Project::mainMeasure() const
{
    const DataSet *first = nullptr;
    for (const DataSet &set : dataSets) {
        if (!set.reading.canBeCharted())
            continue;
        if (set.id == mainSet)
            return &set;
        if (!first || (set.reading.kind == Kind::Mood && first->reading.kind != Kind::Mood))
            first = &set;
    }
    return first;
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
    json.set("main", mainSet);
    json.set("created", created);
    json.set("dataSets", std::move(sets));
    if (city) {
        Json place = Json::object();
        place.set("name", city->name);
        place.set("latitude", city->place.latitude);
        place.set("longitude", city->place.longitude);
        json.set("city", std::move(place));
    }
    Json shown = Json::list();
    for (const Layer layer : layers)
        shown.add(std::string(layerKey(layer)));
    json.set("layers", std::move(shown));
    json.set("mayAskNasa", mayAskNasa);
    if (weather)
        json.set("weather", toJson(*weather));
    return json.write();
}

std::optional<Project> Project::read(std::string_view text)
{
    const auto json = Json::read(text);
    if (!json)
        return std::nullopt;
    const double format = (*json)["format"].toNumber();
    Project project{(*json)["id"].toText(), (*json)["name"].toText(), (*json)["main"].toText(),
                    (*json)["created"].toText(), {}, {}, {}, (*json)["mayAskNasa"].toBool(), {}};
    if (format < 1 || format > FileFormat || project.id.empty())
        return std::nullopt;
    for (const Json &item : (*json)["dataSets"].items()) {
        auto set = dataSetFrom(item);
        if (!set)
            return std::nullopt;
        project.dataSets.push_back(std::move(*set));
    }
    const Json &city = (*json)["city"];
    if (city.type() == Json::Object)
        project.city = City{city["name"].toText(), {city["latitude"].toNumber(), city["longitude"].toNumber()}};
    for (const Json &item : (*json)["layers"].items()) {
        const auto layer = layerFromKey(item.toText()); // a newer app can have more of them
        if (layer && project.city && !project.shows(*layer) && (project.mayAskNasa || !isWeather(*layer)))
            project.layers.push_back(*layer);
    }
    if ((*json)["weather"].type() == Json::Object)
        project.weather = weatherFrom((*json)["weather"]);
    return project;
}

}
