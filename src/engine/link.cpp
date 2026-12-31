// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "link.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace basset {
namespace {
constexpr int FewestForFigure = 3;
constexpr int FewestForAnswer = 30;
constexpr double WeakestLink = 0.2;
constexpr double StrongFrom = 0.5;
// About one unrelated pair in a hundred passes this, if its days are independent.
constexpr double ChanceFactor = 2.6;

// The same for several groups, from the chi-square distribution as Wilson and Hilferty
// approximated it.
double chanceFactor(int groups)
{
    if (groups <= 2)
        return ChanceFactor;
    constexpr double OneInHundred = 2.353; // so that two groups would give 2.6
    const double free = groups - 1;
    const double part = 2 / (9 * free);
    return std::sqrt(free * std::pow(1 - part + OneInHundred * std::sqrt(part), 3));
}

// Values that are equal share the average of their places.
std::vector<double> ranks(const std::vector<double> &values)
{
    std::vector<std::size_t> order(values.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(),
              [&](std::size_t a, std::size_t b) { return values[a] < values[b]; });
    std::vector<double> result(values.size());
    for (std::size_t i = 0; i < order.size();) {
        std::size_t end = i + 1;
        while (end < order.size() && values[order[end]] == values[order[i]])
            ++end;
        for (std::size_t j = i; j < end; ++j)
            result[order[j]] = static_cast<double>(i + end - 1) / 2;
        i = end;
    }
    return result;
}

bool neverChanges(const std::vector<double> &values)
{
    return std::all_of(values.begin(), values.end(), [&](double v) { return v == values.front(); });
}

std::optional<double> correlation(const std::vector<double> &x, const std::vector<double> &y)
{
    if (x.size() < FewestForFigure || neverChanges(x) || neverChanges(y))
        return std::nullopt;
    const double count = static_cast<double>(x.size());
    const double meanX = std::accumulate(x.begin(), x.end(), 0.0) / count;
    const double meanY = std::accumulate(y.begin(), y.end(), 0.0) / count;
    double xy = 0;
    double xx = 0;
    double yy = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        xy += (x[i] - meanX) * (y[i] - meanY);
        xx += (x[i] - meanX) * (x[i] - meanX);
        yy += (y[i] - meanY) * (y[i] - meanY);
    }
    const double result = xy / (std::sqrt(xx) * std::sqrt(yy));
    if (!std::isfinite(result))
        return std::nullopt;
    return std::clamp(result, -1.0, 1.0);
}

// How much each value is like the one `step` places before it: 1 is exactly, 0 not at all.
// The values have an average of 0.
double likeness(const std::vector<double> &values, std::size_t step)
{
    double together = 0;
    double all = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        all += values[i] * values[i];
        if (i >= step)
            together += values[i] * values[i - step];
    }
    return all > 0 ? together / all : 0;
}

// What is left of `y` once the straight line through `x` is taken out.
std::vector<double> without(const std::vector<double> &x, const std::vector<double> &y)
{
    const double count = static_cast<double>(x.size());
    const double meanX = std::accumulate(x.begin(), x.end(), 0.0) / count;
    const double meanY = std::accumulate(y.begin(), y.end(), 0.0) / count;
    double xy = 0;
    double xx = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        xy += (x[i] - meanX) * (y[i] - meanY);
        xx += (x[i] - meanX) * (x[i] - meanX);
    }
    const double slope = xx > 0 ? xy / xx : 0;
    std::vector<double> rest(y.size());
    for (std::size_t i = 0; i < y.size(); ++i)
        rest[i] = y[i] - meanY - slope * (x[i] - meanX);
    return rest;
}

// How many independent days the days are worth. When today is much like yesterday, 90
// days can say as little as 10 would. What counts is what `x` does not explain, so that a
// real effect of something slow, such as daylight, is not held against it. This is
// Bartlett's formula, with what is left taken as an AR(1) series.
double independentDays(const std::vector<double> &x, const std::vector<double> &y)
{
    const double count = static_cast<double>(x.size());
    const double measured = likeness(without(x, y), 1);
    if (measured <= 2 / std::sqrt(count)) // no more than chance gives
        return count;
    const double carried = std::min(0.99, measured + (1 + 4 * measured) / count); // short series show too little
    const std::vector<double> centered = without(std::vector<double>(x.size(), 0.0), x);
    double sum = 0;
    double left = carried;
    for (std::size_t step = 1; step <= x.size() / 3 && left > 1e-4; ++step, left *= carried) {
        const double like = likeness(centered, step);
        if (like <= 0)
            break;
        sum += like * left * (1 - static_cast<double>(step) / count);
    }
    return std::max(3.0, count / (1 + 2 * sum));
}

// Whether two series go together more than chance explains, given how slowly they change.
bool isMoreThanChance(const std::vector<double> &x, const std::vector<double> &y, double factor)
{
    const auto figure = correlation(x, y);
    const double days = std::min(independentDays(x, y), independentDays(y, x));
    return figure && std::abs(*figure) > factor / std::sqrt(days);
}

Answer answered(const std::vector<Pair> &pairs, std::optional<double> figure, const std::vector<double> &x,
                const std::vector<double> &y, int groups)
{
    Answer result;
    result.correlation = figure;
    result.days = static_cast<int>(pairs.size());
    result.moreNeeded = std::max(0, FewestForAnswer - result.days);
    if (result.moreNeeded > 0 || !figure)
        return result;
    const double size = std::abs(*figure);
    const double factor = chanceFactor(groups);
    if (size <= std::max(WeakestLink, factor / std::sqrt(result.days))) {
        result.verdict = Verdict::NoClearLink;
        return result;
    }
    bool isSure = isMoreThanChance(x, y, factor);
    // Two things that both rise or fall all along always go together.
    std::vector<double> time;
    for (const Pair &pair : pairs)
        time.push_back(pair.day.number());
    const double clear = 2 / std::sqrt(result.days);
    if (isSure && std::abs(correlation(time, x).value_or(0)) > clear && std::abs(correlation(time, y).value_or(0)) > clear) {
        const auto restX = without(time, x);
        const auto restY = without(time, y);
        isSure = correlation(restX, restY).value_or(0) * correlation(x, y).value_or(0) > 0
            && isMoreThanChance(restX, restY, factor);
    }
    result.verdict = !isSure ? Verdict::MayBeChance : size > StrongFrom ? Verdict::StrongLink : Verdict::Link;
    return result;
}

void split(const std::vector<Pair> &pairs, std::vector<double> &x, std::vector<double> &y)
{
    for (const Pair &pair : pairs) {
        x.push_back(pair.first);
        y.push_back(pair.second);
    }
}
}

// Keeps the average right after every value.
static void add(Group &group, double value)
{
    ++group.days;
    group.average += (value - group.average) / group.days;
}

Matched match(const DailyValues &first, const DailyValues &second, Day from, Day to, int shift)
{
    Matched matched;
    for (int number = from.number(); number <= to.number(); ++number) {
        const auto a = first.find(Day(number));
        const auto b = second.find(Day(number - shift));
        if (a != first.end() && b != second.end())
            matched.pairs.push_back({Day(number), a->second, b->second});
        else
            ++matched.leftOut;
    }
    return matched;
}

std::optional<double> pearson(const std::vector<Pair> &pairs)
{
    std::vector<double> x;
    std::vector<double> y;
    split(pairs, x, y);
    return correlation(x, y);
}

std::optional<double> spearman(const std::vector<Pair> &pairs)
{
    std::vector<double> x;
    std::vector<double> y;
    split(pairs, x, y);
    return correlation(ranks(x), ranks(y));
}

std::vector<Group> thirds(const std::vector<Pair> &pairs)
{
    std::vector<Group> groups(3);
    if (pairs.empty())
        return groups;
    std::vector<double> sorted;
    for (const Pair &pair : pairs)
        sorted.push_back(pair.second);
    std::sort(sorted.begin(), sorted.end());
    const double middle = sorted[sorted.size() / 3];
    const double top = sorted[sorted.size() * 2 / 3];
    for (const Pair &pair : pairs)
        add(groups[pair.second < middle ? 0 : pair.second < top ? 1 : 2], pair.first);
    return groups;
}

std::vector<Group> halves(const std::vector<Pair> &pairs, double limit)
{
    std::vector<Group> groups(2);
    for (const Pair &pair : pairs)
        add(groups[pair.second < limit ? 0 : 1], pair.first);
    return groups;
}

std::vector<Group> byCategory(const std::vector<Pair> &pairs, std::size_t categories)
{
    std::vector<Group> groups(categories);
    for (const Pair &pair : pairs)
        add(groups[static_cast<std::size_t>(pair.second)], pair.first);
    return groups;
}

std::optional<double> correlationRatio(const std::vector<Pair> &pairs, const std::vector<Group> &groups)
{
    std::vector<double> x;
    std::vector<double> y;
    split(pairs, x, y);
    if (x.size() < FewestForFigure || neverChanges(x) || neverChanges(y))
        return std::nullopt;
    const double mean = std::accumulate(x.begin(), x.end(), 0.0) / static_cast<double>(x.size());
    double between = 0;
    double all = 0;
    for (const Group &group : groups)
        between += group.days * (group.average - mean) * (group.average - mean);
    for (const double value : x)
        all += (value - mean) * (value - mean);
    const double result = std::sqrt(between / all);
    return std::isfinite(result) ? std::optional(std::clamp(result, 0.0, 1.0)) : std::nullopt;
}

Answer answer(const std::vector<Pair> &pairs)
{
    std::vector<double> x;
    std::vector<double> y;
    split(pairs, x, y);
    return answered(pairs, correlation(x, y), x, y, 2);
}

Answer answer(const std::vector<Pair> &pairs, const std::vector<Group> &groups)
{
    std::vector<double> x;
    std::vector<double> y; // what each category is on average
    for (const Pair &pair : pairs) {
        x.push_back(pair.first);
        y.push_back(groups[static_cast<std::size_t>(pair.second)].average);
    }
    const auto present = std::count_if(groups.begin(), groups.end(), [](const Group &group) { return group.days > 0; });
    return answered(pairs, correlationRatio(pairs, groups), x, y, static_cast<int>(present));
}

}
