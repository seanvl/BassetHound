// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Daylight, and the cities it is worked out for.

#include "helpers.h"
#include "cities.h"
#include "daylight.h"

#include <fstream>
#include <iterator>

using namespace basset;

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

int main()
{
    sunTimes();
    cities();
    return report();
}
