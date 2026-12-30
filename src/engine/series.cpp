// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "series.h"

#include <algorithm>

namespace basset {

using Values = std::vector<std::optional<double>>;

static std::optional<double> averageOf(const Values &values, std::size_t from, std::size_t end)
{
    double sum = 0;
    int count = 0;
    for (std::size_t i = from; i < end; ++i) {
        if (values[i]) {
            sum += *values[i];
            ++count;
        }
    }
    return count ? std::optional(sum / count) : std::nullopt;
}

Series Series::from(const DailyValues &days)
{
    Series series;
    if (days.empty())
        return series;
    series.firstDay = days.begin()->first;
    const auto place = [&](Day day) {
        return static_cast<std::size_t>(day.number() - series.firstDay.number());
    };
    series.values.resize(place(days.rbegin()->first) + 1);
    for (const auto &[day, value] : days)
        series.values[place(day)] = value;
    return series;
}

Series Series::last(std::size_t days) const
{
    const std::size_t skipped = values.size() - std::min(days, values.size());
    return {dayAt(skipped), Values(values.begin() + static_cast<std::ptrdiff_t>(skipped), values.end())};
}

std::optional<double> Series::average() const
{
    return averageOf(values, 0, values.size());
}

int Series::usualGap() const
{
    std::vector<int> gaps;
    int previous = -1;
    for (int i = 0; i < static_cast<int>(values.size()); ++i) {
        if (!values[static_cast<std::size_t>(i)])
            continue;
        if (previous >= 0)
            gaps.push_back(i - previous);
        previous = i;
    }
    if (gaps.empty())
        return 1;
    const auto middle = gaps.begin() + static_cast<std::ptrdiff_t>(gaps.size() / 2);
    std::nth_element(gaps.begin(), middle, gaps.end());
    return *middle;
}

Series Series::movingAverage(int reach) const
{
    const auto near = static_cast<std::size_t>(reach);
    Series result{firstDay, Values(values.size())};
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i])
            result.values[i] = averageOf(values, i > near ? i - near : 0,
                                         std::min(values.size(), i + near + 1));
    }
    return result;
}

}
