// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Weather from NASA.

#include "helpers.h"
#include "project.h"
#include "weather.h"

using namespace basset;

// A reply with the shape of NASA's.
static std::string reply(const std::string &temperature, const std::string &rain)
{
    return R"({"type": "Feature", "geometry": {"type": "Point", "coordinates": [10.8, 59.9, 230.1]},
        "properties": {"parameter": {"T2M": {)" + temperature + R"(}, "PRECTOTCORR": {)" + rain + R"(}}},
        "header": {"api": {"version": "v2.8.0", "name": "POWER Daily API"}, "fill_value": -999.0},
        "messages": []})";
}

static void weather()
{
    const Place oslo{59.91, 10.75};
    SAME(nasaQuery(oslo, {*Day::from(2025, 1, 2), *Day::from(2025, 12, 31)}),
         "parameters=T2M,PRECTOTCORR,SNODP,CLOUD_AMT,PS&latitude=59.9&longitude=10.8&community=AG"
         "&start=20250102&end=20251231&format=JSON&time-standard=LST");
    const auto south = nasaQuery({-0.18, -78.47}, {Day(20000), Day(20000)});
    CHECK(south.find("&latitude=-0.2&longitude=-78.5&") != south.npos);

    auto read = readNasa(reply(R"("20250101": -3.5, "20250102": -999.0)", R"("20250101": 0.0, "20250102": 4.1)"));
    CHECK(read.has_value());
    SAME(read->version, "v2.8.0");
    SAME(read->figures[Layer::Temperature].size(), 1u); // the fill value is not a temperature
    SAME(read->figures[Layer::Temperature].begin()->second, -3.5);
    SAME(read->figures[Layer::Rain].size(), 2u);
    for (const std::string text : {"", "<html>Busy</html>", "{}", R"({"properties": {"parameter": {}}, "header": {}})",
                                   R"({"messages": ["Wrong date"], "header": {}})"})
        CHECK(!readNasa(text));
    CHECK(!readNasa(reply(R"("2025-01-01": 1)", "")));

    // What to ask for.
    const Day today(20500);
    const auto ask = [&](const std::vector<Weather> &saved, int first, int last, Place place) {
        const auto days = weatherToAsk(saved, place, {Day(first), Day(last)}, today);
        return days ? std::to_string(days->first.number()) + '-' + std::to_string(days->last.number()) : "";
    };
    std::vector<Weather> saved;
    SAME(ask(saved, 20000, 20499, oslo), "20000-20499");
    SAME(ask(saved, 100, 20600, oslo), "4018-20500"); // from 1981 until today
    SAME(Day(FirstWeatherDay).toString(), "1981-01-01");
    SAME(ask(saved, 20501, 20600, oslo), "");
    SAME(ask(saved, 100, 200, oslo), "");

    saved = {Weather{roughly(oslo), {Day(20000), Day(20499)}, today, "", {}}};
    SAME(ask(saved, 20000, 20499, oslo), ""); // at most once a day
    SAME(ask(saved, 20000, 20500, oslo), "20350-20500"); // a new record
    SAME(ask(saved, 19000, 20499, oslo), "19000-20499"); // older records
    SAME(ask(saved, 20000, 20499, {51.5, -0.1}), "20000-20499"); // another city
    saved[0].asked = Day(20499);
    SAME(ask(saved, 20000, 20499, oslo), "20349-20499"); // late and early figures again
    SAME(ask(saved, 20000, 20100, oslo), ""); // final by now
    saved[0].days = {Day(20000), Day(20100)};
    SAME(ask(saved, 20450, 20499, oslo), "20101-20499"); // no hole in between
    saved[0].days = {Day(20400), Day(20499)};
    SAME(ask(saved, 20000, 20100, oslo), "20000-20399");

    CHECK(mayStillCome(Layer::Rain, Day(20490), today));
    CHECK(!mayStillCome(Layer::Rain, Day(20410), today));
    CHECK(mayStillCome(Layer::Cloud, Day(20410), today));

    // Newer figures replace older ones, but a missing one never does.
    saved = {Weather{roughly(oslo), {Day(1), Day(3)}, Day(5), "a", {{Layer::Rain, {{Day(1), 1.0}, {Day(2), 2.0}}}}}};
    addWeather(saved, {roughly(oslo), {Day(2), Day(4)}, Day(6), "b", {{Layer::Rain, {{Day(3), 3.0}, {Day(1), 9.0}}}}});
    CHECK((saved[0].figures[Layer::Rain] == DailyValues{{Day(1), 9.0}, {Day(2), 2.0}, {Day(3), 3.0}}));
    SAME(saved[0].days.first.number(), 1);
    SAME(saved[0].days.last.number(), 4);
    SAME(saved[0].asked.number(), 6);
    addWeather(saved, {{51.5, -0.1}, {Day(2), Day(4)}, Day(6), "b", {}});
    SAME(saved.size(), 2u); // another place
    CHECK(weatherAt(saved, {51.52, -0.09}) == &saved[1]);
    CHECK(weatherAt(saved, oslo) == &saved[0]);
    CHECK(!weatherAt(saved, {0, 0}));

    // Many dry days would all land in the same third.
    const auto groups = halves(pairsOf({1, 2, 3, 4, 8}, {0, 0, 0.9, 1, 20}), 1);
    SAME(groups[0].days, 3);
    SAME(groups[0].average, 2.0);
    SAME(groups[1].average, 6.0);
    for (const Layer layer : AllLayers)
        CHECK(layerFromKey(layerKey(layer)) == layer);
    CHECK(!layerFromKey("moonlight"));
}

int main()
{
    weather();
    return report();
}
