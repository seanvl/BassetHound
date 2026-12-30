// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

namespace basset {

// One place for every day from the first to the last, for drawing. A day
// without a record has no value; it is never treated as zero.
struct Series
{
    Day firstDay;
    std::vector<std::optional<double>> values;

    static Series from(const DailyValues &days);

    Day dayAt(std::size_t index) const { return Day(firstDay.number() + static_cast<int>(index)); }
    // The last `days` days, or everything if there are fewer.
    Series last(std::size_t days) const;

    std::optional<double> average() const;
    // The usual number of days from one record to the next: 1 for a daily
    // record, about 30 for a monthly one.
    int usualGap() const;
    // The average of the recorded days within `reach` days either side of each
    // day. Days without a record of their own stay empty.
    Series movingAverage(int reach) const;
};

}
