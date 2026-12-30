// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "daylight.h"

#include <cmath>

namespace basset {
namespace {
constexpr double Pi = 3.14159265358979323846;
constexpr double Radians = Pi / 180;
// The sun's center is this far below the horizon when its top edge appears: half
// its width, plus how much the air bends its light.
constexpr double Horizon = -0.833 * Radians;

struct Sun
{
    double declination; // how far north or south it stands, in radians
    double equationOfTime; // minutes that a sundial is ahead of the clock
};

// The equations NOAA publishes for its solar calculator, from Jean Meeus's
// "Astronomical Algorithms". `days` counts from noon UTC on January 1, 2000.
Sun sunAt(double days)
{
    const double century = days / 36525;
    const double longitude =
        std::fmod(280.46646 + century * (36000.76983 + century * 0.0003032), 360) * Radians;
    const double anomaly = (357.52911 + century * (35999.05029 - 0.0001537 * century)) * Radians;
    const double eccentricity = 0.016708634 - century * (0.000042037 + 0.0000001267 * century);
    const double center = (std::sin(anomaly) * (1.914602 - century * (0.004817 + 0.000014 * century))
                           + std::sin(2 * anomaly) * (0.019993 - 0.000101 * century)
                           + std::sin(3 * anomaly) * 0.000289) * Radians;
    const double node = (125.04 - 1934.136 * century) * Radians;
    const double apparent = longitude + center - (0.00569 + 0.00478 * std::sin(node)) * Radians;
    const double tilt = (23.0 + (26.0 + (21.448 - century * (46.8150 + century * (0.00059 - century * 0.001813)))
                                 / 60) / 60 + 0.00256 * std::cos(node)) * Radians;
    const double y = std::tan(tilt / 2) * std::tan(tilt / 2);
    const double equation = y * std::sin(2 * longitude) - 2 * eccentricity * std::sin(anomaly)
        + 4 * eccentricity * y * std::sin(anomaly) * std::cos(2 * longitude)
        - 0.5 * y * y * std::sin(4 * longitude)
        - 1.25 * eccentricity * eccentricity * std::sin(2 * anomaly);
    return {std::asin(std::sin(tilt) * std::sin(apparent)), 4 * equation / Radians};
}

// Half the length of the day as an angle. Nothing when the sun stays up or down.
std::optional<double> hourAngle(double latitude, double declination, bool *alwaysUp)
{
    const double cosine = (std::sin(Horizon) - std::sin(latitude) * std::sin(declination))
        / (std::cos(latitude) * std::cos(declination));
    *alwaysUp = cosine < -1;
    if (!(cosine >= -1 && cosine <= 1))
        return std::nullopt;
    return std::acos(cosine);
}
}

Daylight daylightOn(Day day, Place place)
{
    const double midnight = day.number() - 10957.5; // in days from noon on January 1, 2000
    const double latitude = place.latitude * Radians;
    const double noonGuess = 720 - 4 * place.longitude;

    // The sun moves a little during the day, so each time is worked out again
    // from where the sun is at that moment.
    const auto timeOf = [&](int side, bool *alwaysUp) -> std::optional<double> {
        double minutes = noonGuess;
        for (int pass = 0; pass < 4; ++pass) {
            const Sun sun = sunAt(midnight + minutes / 1440);
            const auto angle = hourAngle(latitude, sun.declination, alwaysUp);
            if (!angle)
                return std::nullopt;
            minutes = noonGuess - sun.equationOfTime + side * 4 * *angle / Radians;
        }
        return minutes;
    };

    Daylight result;
    bool alwaysUp = false;
    result.sunrise = timeOf(-1, &alwaysUp);
    if (result.sunrise)
        result.sunset = timeOf(1, &alwaysUp);
    if (result.sunrise && result.sunset) {
        result.hours = (*result.sunset - *result.sunrise) / 60;
    } else {
        result.sunrise.reset();
        result.sunset.reset();
        result.hours = alwaysUp ? 24 : 0;
    }
    return result;
}

DailyValues daylightHours(Day from, Day to, Place place)
{
    DailyValues values;
    for (int number = from.number(); number <= to.number(); ++number)
        values[Day(number)] = daylightOn(Day(number), place).hours;
    return values;
}

}
