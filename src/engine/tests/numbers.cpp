// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "check.h"
#include "daylight.h"
#include "importer.h"
#include "link.h"
#include "series.h"
#include "weather.h"
#include "words.h"

#include <fstream>
#include <iterator>

using namespace basset;

static std::vector<Pair> pairsOf(const std::vector<double> &x, const std::vector<double> &y)
{
    std::vector<Pair> pairs;
    for (std::size_t i = 0; i < x.size(); ++i)
        pairs.push_back({Day(int(i)), x[i], y[i]});
    return pairs;
}

// The expected figures come from SciPy 1.x, and have to agree to far more than
// the 4 decimal places that the requirements ask for.
static void correlations()
{
    std::vector<double> x;
    std::vector<double> y;
    for (int i = 0; i < 40; ++i) {
        x.push_back((i * 37) % 23 + 0.1 * i);
        y.push_back((i * 17) % 11 + 0.3 * x.back());
    }
    NEAR(*pearson(pairsOf(x, y)), 0.6165872171654844, 1e-12);
    NEAR(*spearman(pairsOf(x, y)), 0.6112570356472796, 1e-12);

    const auto ties = pairsOf({1, 2, 2, 3, 5, 5, 5, 9}, {2, 1, 4, 4, 6, 5, 9, 7});
    NEAR(*pearson(ties), 0.7487594622209764, 1e-12);
    NEAR(*spearman(ties), 0.8706358081229184, 1e-12);

    NEAR(*pearson(pairsOf({1, 2, 3}, {6, 4, 2})), -1.0, 1e-12);
    CHECK(!pearson(pairsOf({1, 2}, {1, 2}))); // too few
    CHECK(!pearson(pairsOf({1, 2, 3}, {0.1, 0.1, 0.1}))); // never changes
    CHECK(!spearman(pairsOf({4, 4, 4}, {1, 2, 3})));
    CHECK(!pearson({}));
}

static void matching()
{
    const DailyValues a{{Day(1), 1}, {Day(2), 2}, {Day(4), 4}, {Day(9), 9}};
    const DailyValues b{{Day(1), 10}, {Day(3), 30}, {Day(4), 40}};
    auto matched = match(a, b, Day(1), Day(5));
    SAME(matched.pairs.size(), 2u); // a gap in either set is left out, never filled
    SAME(matched.leftOut, 3);
    SAME(matched.pairs[1].second, 40.0);

    matched = match(a, b, Day(1), Day(5), 1); // against the day before
    SAME(matched.pairs.size(), 2u);
    SAME(matched.pairs[0].first, 2.0);
    SAME(matched.pairs[0].second, 10.0);
    SAME(matched.pairs[1].first, 4.0);
    SAME(matched.pairs[1].second, 30.0);
}

static void answers()
{
    std::vector<double> days;
    std::vector<double> follows;
    std::vector<double> unrelated;
    for (int i = 0; i < 100; ++i) {
        days.push_back(i);
        follows.push_back(i + (i * 37) % 23);
        unrelated.push_back((i * 37) % 23);
    }
    const auto verdict = [](const std::vector<Pair> &pairs) { return answer(pairs, pearson(pairs)); };
    CHECK(verdict(pairsOf(days, follows)).verdict == Verdict::StrongLink);
    CHECK(verdict(pairsOf(days, unrelated)).verdict == Verdict::NoClearLink);
    days.resize(12);
    const auto few = verdict(pairsOf(days, days));
    CHECK(few.verdict == Verdict::NotEnoughData); // however strong it looks
    SAME(few.moreNeeded, 18);
    NEAR(*few.correlation, 1.0, 1e-12); // the figure is still there
    const auto none = verdict(pairsOf(std::vector<double>(40, 5.0), std::vector<double>(40, 1.0)));
    CHECK(none.verdict == Verdict::NotEnoughData);
    CHECK(!none.correlation);

    const auto groups = thirds(pairsOf({1, 2, 3, 4, 5, 6}, {10, 20, 30, 40, 50, 60}));
    SAME(groups[0].average, 1.5);
    SAME(groups[1].average, 3.5);
    SAME(groups[2].average, 5.5);
    SAME(groups[2].days, 2);
}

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

static void series()
{
    const auto made = Series::from({{Day(10), 0.0}, {Day(11), 0.3}, {Day(13), 0.9}});
    SAME(made.values.size(), 4u);
    CHECK(!made.values[2]); // a gap stays a gap
    NEAR(*made.average(), 0.4, 1e-12);
    const auto trend = made.movingAverage(1);
    NEAR(*trend.values[0], 0.15, 1e-12);
    CHECK(!trend.values[2]);
    NEAR(*trend.values[3], 0.9, 1e-12);
    SAME(made.last(2).firstDay.number(), 12);
    SAME(made.last(2).values.size(), 2u);
    SAME(made.last(99).values.size(), 4u);
    SAME(made.usualGap(), 2);
    SAME(Series::from({{Day(1), 1.0}, {Day(8), 1.0}, {Day(15), 1.0}}).usualGap(), 7);
    SAME(Series().usualGap(), 1);
    CHECK(!Series().average());
    SAME(Series().last(5).values.size(), 0u);
}

// The expected times come from PyEphem, which works them out another way. They
// are minutes after midnight UTC.
static void sunTimes()
{
    const struct { const char *place; double latitude, longitude; int year, month, day; double rise, set; } cases[] = {
        {"Oslo", 59.91, 10.75, 2025, 1, 15, 483.62, 889.87},
        {"Oslo", 59.91, 10.75, 2025, 3, 20, 318.24, 1051.88},
        {"Oslo", 59.91, 10.75, 2025, 6, 21, 113.83, 1243.84},
        {"Oslo", 59.91, 10.75, 2025, 10, 5, 332.32, 997.16},
        {"Oslo", 59.91, 10.75, 2025, 12, 21, 498.23, 852.11},
        {"Quito", -0.18, -78.47, 2025, 1, 15, 679.52, 1407.36},
        {"Quito", -0.18, -78.47, 2025, 3, 20, 677.93, 1404.42},
        {"Quito", -0.18, -78.47, 2025, 6, 21, 672.42, 1399.15},
        {"Quito", -0.18, -78.47, 2025, 10, 5, 658.84, 1385.49},
        {"Quito", -0.18, -78.47, 2025, 12, 21, 668.11, 1396.23},
        {"Sydney", -33.87, 151.21, 2025, 1, 15, -300.28, 548.92},
        {"Sydney", -33.87, 151.21, 2025, 3, 20, -241.86, 486.61},
        {"Sydney", -33.87, 151.21, 2025, 6, 21, -180.00, 413.85},
        {"Sydney", -33.87, 151.21, 2025, 10, 5, -272.90, 480.72},
        {"Sydney", -33.87, 151.21, 2025, 12, 21, -319.25, 545.52},
        {"Tromso", 69.65, 18.96, 2025, 3, 20, 282.82, 1022.44},
        {"Tromso", 69.65, 18.96, 2025, 10, 5, 315.51, 947.68},
        {"Anchorage", 61.22, -149.9, 2025, 1, 15, 1136.05, 1522.97},
        {"Anchorage", 61.22, -149.9, 2025, 3, 20, 959.18, 1695.97},
        {"Anchorage", 61.22, -149.9, 2025, 6, 21, 740.30, 1902.73},
        {"Anchorage", 61.22, -149.9, 2025, 10, 5, 977.63, 1636.72},
        {"Anchorage", 61.22, -149.9, 2025, 12, 21, 1154.53, 1481.46},
    };
    for (const auto &c : cases) {
        const auto light = daylightOn(*Day::from(c.year, c.month, c.day), {c.latitude, c.longitude});
        CHECK(light.sunrise && light.sunset);
        if (!light.sunrise || !light.sunset)
            continue;
        NEAR(*light.sunrise, c.rise, 0.5);
        NEAR(*light.sunset, c.set, 0.5);
        NEAR(light.hours, (c.set - c.rise) / 60, 0.01);
    }
    // Far north, the sun stays up in June and down in December.
    const Place tromso{69.65, 18.96};
    const auto june = daylightOn(*Day::from(2025, 6, 21), tromso);
    SAME(june.hours, 24.0);
    CHECK(!june.sunrise && !june.sunset);
    SAME(daylightOn(*Day::from(2025, 12, 21), tromso).hours, 0.0);
    CHECK(std::isfinite(daylightOn(*Day::from(2025, 6, 21), {90, 0}).hours));
}

static void cities()
{
    // Git writes Windows line ends on Windows.
    SAME(Cities("Oslo\t\tNorway\t59.91\t10.75\r\nBergen\t\tNorway\t60.39\t5.33\r\n").size(), size_t(2));
    std::ifstream file(CITIES, std::ios::binary);
    const Cities list(std::string(std::istreambuf_iterator<char>(file), {}));
    CHECK(list.size() > 30000);
    const auto first = [&](const char *typed) {
        const auto found = list.find(typed, 6);
        return found.empty() ? std::string() : found[0].name;
    };
    SAME(first("oslo"), "Oslo, Norway");
    SAME(first("  MALMO "), "Malm\u00f6, Sweden");
    SAME(first("Malm\u00f6"), "Malm\u00f6, Sweden");
    SAME(first("portland"), "Portland, Oregon, United States");
    SAME(first("portland, maine"), "Portland, Maine, United States");
    SAME(first("portland me"), "");
    SAME(first("zzzz"), "");
    SAME(first(""), "");
    SAME(first(","), "");
    SAME(list.find("san", 6).size(), 6u);
    NEAR(list.find("oslo", 1)[0].place.latitude, 59.91, 0.05);
    SAME(folded("\u00c5lesund \u0141\u00f3d\u017a"), "alesund lodz");
}

static void words()
{
    Reading mood;
    mood.kind = Kind::Mood;
    Reading steps;
    steps.name = "Steps";
    const auto say = [](Verdict verdict, double figure, const Reading &measure) {
        return inWords({verdict, figure, 100, 0}, measure, wordsFor(Layer::Daylight));
    };
    SAME(say(Verdict::Link, 0.4, mood).sentence, "Longer days went with a better mood.");
    SAME(say(Verdict::Link, -0.4, mood).sentence, "Shorter days went with a better mood.");
    SAME(say(Verdict::StrongLink, 0.7, steps).verdict, "There is a strong link");
    SAME(say(Verdict::StrongLink, 0.7, steps).sentence, "Longer days went with higher Steps.");
    SAME(say(Verdict::NoClearLink, 0.1, mood).sentence, "No clear link between daylight and your mood.");
    const auto few = inWords({Verdict::NotEnoughData, 0.9, 12, 18}, mood, wordsFor(Layer::Daylight));
    SAME(few.verdict, "Not enough data");
    CHECK(few.more.find("About 18 more") != std::string::npos);
    SAME(inWords({Verdict::Link, -0.4, 100, 0}, steps, wordsFor(Layer::Rain)).sentence,
         "Drier days went with higher Steps.");
    for (const Layer layer : AllLayers)
        CHECK(layer == Layer::Daylight || wordsFor(layer).name != "daylight");
    const auto flat = inWords({Verdict::NotEnoughData, {}, 40, 0}, mood, wordsFor(Layer::Daylight));
    CHECK(flat.sentence.find("Nothing changed") != std::string::npos);
}

// The first test that the requirements agree on (D1): mood against daylight, on
// made-up data that has a real link in it.
static void moodAgainstDaylight()
{
    std::ifstream file(SAMPLES "mood-and-sleep.csv", std::ios::binary);
    FileError error;
    const auto sets = ImportDraft::read(std::string(std::istreambuf_iterator<char>(file), {}), error).dataSets();
    SAME(error.title, "");
    const auto mood = daily(sets[0].records, sets[0].reading);
    const Day first = mood.begin()->first;
    const Day last = mood.rbegin()->first;
    const auto matched = match(mood, daylightHours(first, last, {59.91, 10.75}), first, last);
    SAME(matched.pairs.size(), mood.size());
    SAME(int(matched.pairs.size()) + matched.leftOut, last.number() - first.number() + 1);
    const auto result = answer(matched.pairs, pearson(matched.pairs));
    CHECK(result.verdict == Verdict::Link || result.verdict == Verdict::StrongLink);
    CHECK(*result.correlation > 0);
    const auto groups = thirds(matched.pairs);
    CHECK(groups[2].average > groups[0].average);
    std::cout << "Mood against daylight: " << *result.correlation << " over " << result.days << " days\n";
}

int main()
{
    correlations();
    matching();
    answers();
    series();
    sunTimes();
    cities();
    words();
    weather();
    moodAgainstDaylight();
    return report();
}
