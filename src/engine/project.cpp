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

// Every name that this app reads. All others are kept as they are, so a name that
// is missing here comes back after the app removes it.
const std::vector<std::string_view> ProjectNames{"format", "id", "name", "description", "main",
                                                 "created", "dataSets", "city", "layers"};
const std::vector<std::string_view> DataSetNames{"id", "name", "unit", "kind", "combine", "low", "high",
                                                 "decimalComma", "source", "column", "records",
                                                 "replaced"};
const std::vector<std::string_view> CityNames{"name", "latitude", "longitude"};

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

Json toJson(const DataSet &set)
{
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
    if (!set.column.empty())
        json.set("column", set.column);
    json.set("records", toJson(set.records));
    if (!set.replaced.empty())
        json.set("replaced", toJson(set.replaced));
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
    return set;
}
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
    Json layers = Json::list();
    bool hasDaylight = false;
    for (const std::string &layer : savedLayers) {
        const bool isDaylight = layer == "daylight";
        if (!isDaylight || (showsDaylight && !hasDaylight))
            layers.add(layer);
        hasDaylight = hasDaylight || isDaylight;
    }
    if (showsDaylight && !hasDaylight)
        layers.add("daylight");
    json.set("layers", std::move(layers));
    json.addMissing(others);
    return json.write();
}

std::optional<Project> Project::read(std::string_view text)
{
    const auto json = Json::read(text);
    if (!json)
        return std::nullopt;
    const double format = (*json)["format"].toNumber();
    Project project{(*json)["id"].toText(), (*json)["name"].toText(), (*json)["main"].toText(),
                    (*json)["created"].toText(), {}, {}, false};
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
    for (const Json &layer : (*json)["layers"].items()) {
        project.savedLayers.push_back(layer.toText());
        project.showsDaylight = project.showsDaylight || (layer.toText() == "daylight" && project.city);
    }
    project.others = json->except(ProjectNames);
    return project;
}

}
