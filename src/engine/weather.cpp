// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "weather.h"

#include "json.h"
#include "text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace basset {
namespace {
// NASA replaces the first figures after two to three months. Cloud only arrives by
// then, so this leaves room.
constexpr int DaysUntilFinal = 150;
constexpr int LatestArrival = 14;
constexpr int LatestCloud = 150;

struct Names
{
    Layer layer;
    std::string_view key; // part of the saved file, so never change it
    std::string_view nasa;
};
constexpr std::array<Names, 6> AllNames{{{Layer::Daylight, "daylight", ""},
                                         {Layer::Temperature, "temperature", "T2M"},
                                         {Layer::Rain, "rain", "PRECTOTCORR"},
                                         {Layer::Snow, "snow", "SNODP"},
                                         {Layer::Cloud, "cloud", "CLOUD_AMT"},
                                         {Layer::Pressure, "pressure", "PS"}}};

std::string compact(Day day) // 20260505
{
    std::string text = day.toString();
    text.erase(std::remove(text.begin(), text.end(), '-'), text.end());
    return text;
}

std::optional<Day> readCompact(const std::string &text)
{
    if (text.size() != 8 || text.find_first_not_of("0123456789") != text.npos)
        return std::nullopt;
    return Day::from(std::stoi(text.substr(0, 4)), std::stoi(text.substr(4, 2)), std::stoi(text.substr(6)));
}
}

std::string_view layerKey(Layer layer)
{
    return AllNames[static_cast<std::size_t>(layer)].key;
}

std::optional<Layer> layerFromKey(std::string_view key)
{
    for (const Names &names : AllNames) {
        if (names.key == key)
            return names.layer;
    }
    return std::nullopt;
}

Place roughly(Place place)
{
    return {std::round(place.latitude * 10) / 10, std::round(place.longitude * 10) / 10};
}

bool samePlace(Place a, Place b)
{
    return std::abs(a.latitude - b.latitude) < 0.01 && std::abs(a.longitude - b.longitude) < 0.01;
}

const Weather *weatherAt(const std::vector<Weather> &saved, Place place)
{
    const auto it = std::find_if(saved.begin(), saved.end(), [&](const Weather &weather) {
        return samePlace(weather.place, roughly(place));
    });
    return it == saved.end() ? nullptr : &*it;
}

std::optional<DayRange> weatherToAsk(const std::vector<Weather> &all, Place place, DayRange wanted,
                                     Day today)
{
    int first = std::max(wanted.first.number(), FirstWeatherDay);
    int last = std::min(wanted.last.number(), today.number());
    if (first > last)
        return std::nullopt;
    const Weather *saved = weatherAt(all, place);
    if (!saved)
        return DayRange{Day(first), Day(last)};

    const int from = saved->days.first.number();
    const int to = saved->days.last.number();
    const bool startsEarlier = first < from;
    const bool endsLater = last > to;
    if (!startsEarlier && !endsLater && !(saved->asked < today))
        return std::nullopt;
    if (!startsEarlier)
        first = std::max(first, saved->asked.number() - DaysUntilFinal);
    // Leave no hole between the saved days and the new ones.
    if (endsLater)
        first = std::min(first, to + 1);
    if (startsEarlier)
        last = std::max(last, from - 1);
    if (first > last)
        return std::nullopt;
    return DayRange{Day(first), Day(last)};
}

bool mayStillCome(Layer layer, Day day, Day today)
{
    return today.number() - day.number() <= (layer == Layer::Cloud ? LatestCloud : LatestArrival);
}

std::string nasaQuery(Place place, DayRange days)
{
    std::string query = "parameters=";
    for (const Names &names : AllNames) {
        if (!isWeather(names.layer))
            continue;
        if (query.back() != '=')
            query += ',';
        query += names.nasa;
    }
    const Place sent = roughly(place);
    char where[64];
    // Whole tenths, because printf could write a decimal comma.
    const auto tenths = [](double degrees) { return static_cast<int>(std::lround(degrees * 10)); };
    const int latitude = tenths(sent.latitude);
    const int longitude = tenths(sent.longitude);
    std::snprintf(where, sizeof where, "&latitude=%s%d.%d&longitude=%s%d.%d", latitude < 0 ? "-" : "",
                  std::abs(latitude) / 10, std::abs(latitude) % 10, longitude < 0 ? "-" : "",
                  std::abs(longitude) / 10, std::abs(longitude) % 10);
    return query + where + "&community=AG&start=" + compact(days.first) + "&end=" + compact(days.last)
        + "&format=JSON&time-standard=LST";
}

std::optional<Weather> readNasa(std::string_view reply)
{
    const auto json = Json::read(reply);
    if (!json)
        return std::nullopt;
    const Json &parameters = (*json)["properties"]["parameter"];
    const Json &header = (*json)["header"];
    if (parameters.type() != Json::Object || header.type() != Json::Object)
        return std::nullopt;
    const double missing = header["fill_value"].toNumber(-999);

    Weather weather{};
    weather.version = header["api"]["version"].toText();
    for (const Names &names : AllNames) {
        const Json &days = parameters[names.nasa];
        if (!isWeather(names.layer) || days.type() != Json::Object)
            continue;
        DailyValues &values = weather.figures[names.layer];
        for (std::size_t i = 0; i < days.items().size(); ++i) {
            const auto day = readCompact(days.names()[i]);
            if (!day)
                return std::nullopt;
            const Json &value = days.at(i);
            // Nothing that is measured here comes near the number for "missing".
            if (value.type() == Json::Number && value.toNumber() != missing && value.toNumber() > -900)
                values[*day] = value.toNumber();
        }
    }
    if (weather.figures.empty())
        return std::nullopt;
    return weather;
}

void addWeather(std::vector<Weather> &all, Weather fresh)
{
    const auto saved = std::find_if(all.begin(), all.end(), [&](const Weather &weather) {
        return samePlace(weather.place, fresh.place);
    });
    if (saved == all.end()) {
        all.push_back(std::move(fresh));
        return;
    }
    saved->days.first = std::min(saved->days.first, fresh.days.first);
    saved->days.last = std::max(saved->days.last, fresh.days.last);
    saved->asked = fresh.asked;
    saved->version = fresh.version;
    for (const auto &[layer, values] : fresh.figures) {
        for (const auto &[day, value] : values)
            saved->figures[layer][day] = value;
    }
}

}
