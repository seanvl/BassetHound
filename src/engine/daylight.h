// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

// Sunrise, sunset and hours of daylight, worked out on the device from the date
// and place, with no internet connection.
namespace basset {

struct Place
{
    double latitude = 0; // north is positive
    double longitude = 0; // east is positive
};

struct Daylight
{
    double hours = 0; // 24 when the sun never sets, 0 when it never rises
    // Minutes after midnight UTC, on the local calendar day. They can be below 0
    // or above 1440 far from Greenwich. Empty when the sun never sets or rises.
    std::optional<double> sunrise;
    std::optional<double> sunset;
};

// Sunrise and sunset are when the top edge of the sun touches a flat horizon.
Daylight daylightOn(Day day, Place place);

// Hours of daylight for each day, from one day to another, both included.
DailyValues daylightHours(Day from, Day to, Place place);

}
