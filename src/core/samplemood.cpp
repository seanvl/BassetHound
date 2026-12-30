// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "samplemood.h"

#include <algorithm>
#include <cmath>
#include <random>

DailySeries sampleMood(QDate lastDay, int days)
{
    DailySeries series{lastDay.addDays(1 - days), {}};
    series.values.reserve(days);

    // Only the raw generator is used, because the standard distributions give
    // different numbers on different platforms.
    std::minstd_rand generator(11);
    const auto random = [&generator] {
        return double(generator() - generator.min()) / (generator.max() - generator.min());
    };

    double drift = 0;
    for (int i = 0; i < days; ++i) {
        const double noise = (random() + random() + random() - 1.5) * 0.55;
        drift = 0.8 * drift + (random() - 0.5) * 0.3;
        const double slowSwing = 0.16 + 0.32 * std::sin(i / 27.0);
        const bool missed = random() < 0.05;
        if (missed)
            series.values.append(std::nullopt);
        else
            series.values.append(std::clamp(slowSwing + drift + noise, -1.0, 1.0));
    }
    return series;
}
