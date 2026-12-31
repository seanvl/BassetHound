// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "daylight.h"
#include "json.h"

#include <array>
#include <map>
#include <string>
#include <string_view>

// What can be laid under a measure, and the weather that NASA POWER gives for a
// place. Nothing here goes online: the app asks, and this says what to ask for
// and reads the reply.
namespace basset {

enum class Layer { Daylight, Temperature, Rain, Snow, Cloud, Pressure };
constexpr std::array<Layer, 6> AllLayers{Layer::Daylight, Layer::Temperature, Layer::Rain,
                                         Layer::Snow, Layer::Cloud, Layer::Pressure};
constexpr bool isWeather(Layer layer) { return layer != Layer::Daylight; }

// The word for a layer in a project's file and in the screens' code.
std::string_view layerKey(Layer layer);
std::optional<Layer> layerFromKey(std::string_view key);

struct DayRange
{
    Day first;
    Day last;
};

// Weather that was looked up for one place. Temperature is in °C, rain in mm of
// water (with melted snow), snow in cm lying on the ground, cloud in % of the
// sky and pressure in kPa, each for a whole day.
struct Weather
{
    Place place;
    DayRange days; // that were asked for, whether or not there was an answer
    Day asked; // when
    std::string version; // of NASA's service, for its reference
    std::map<Layer, DailyValues> figures;
    // What a newer app saved: its kinds of weather, day by day, and other details.
    std::map<std::string, std::map<Day, Json>> otherFigures = {};
    Json others = {};
};

// The place that is sent instead of the real one: rounded to a tenth of a degree,
// which is never more than about 8 km away. NASA's own figures are coarser.
Place roughly(Place place);
bool samePlace(Place a, Place b);

// The days to ask for so that `wanted` is covered, or nothing when there is no
// need. Recent days are asked for again, at most once a day, because figures
// arrive late and NASA replaces the first ones with better ones.
std::optional<DayRange> weatherToAsk(const std::vector<Weather> &saved, Place place, DayRange wanted,
                                     Day today);
constexpr int FirstWeatherDay = 4018; // January 1, 1981

// What was looked up for a place, or null.
const Weather *weatherAt(const std::vector<Weather> &saved, Place place);

// Whether a missing figure may only be late. Most arrive within days, but cloud
// takes about three months.
bool mayStillCome(Layer layer, Day day, Day today);

// The part of the address after the question mark.
std::string nasaQuery(Place place, DayRange days);

// The reply, with `place`, `days` and `asked` left to the caller. Nothing if it
// can't be read.
std::optional<Weather> readNasa(std::string_view reply);

// Adds a newer answer. Weather for other places stays, and a figure that is
// missing from the new answer keeps its old value.
void addWeather(std::vector<Weather> &saved, Weather fresh);

}
