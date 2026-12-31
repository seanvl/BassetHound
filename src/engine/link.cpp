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

Answer answer(const std::vector<Pair> &pairs, std::optional<double> correlation, int groups)
{
    Answer result;
    result.correlation = correlation;
    result.days = static_cast<int>(pairs.size());
    result.moreNeeded = std::max(0, FewestForAnswer - result.days);
    if (result.moreNeeded > 0 || !correlation)
        return result;
    const double size = std::abs(*correlation);
    const double needed = std::max(WeakestLink, chanceFactor(groups) / std::sqrt(result.days));
    result.verdict = size <= needed ? Verdict::NoClearLink
        : size > StrongFrom         ? Verdict::StrongLink
                                    : Verdict::Link;
    return result;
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

}
