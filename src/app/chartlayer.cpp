// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "chartlayer.h"

#include "convert.h"
#include "layertext.h"
#include "series.h"
#include "spans.h"
#include "yesno.h"
#include "yesnotext.h"

#include <QLocale>

#include <algorithm>
#include <cmath>

using namespace basset;

namespace {
DailyValues between(const DailyValues &all, Day from, Day to)
{
    DailyValues values;
    for (auto it = all.lower_bound(from); it != all.end() && !(to < it->first); ++it)
        values.emplace_hint(values.end(), it->first, it->second);
    return values;
}

// Enough to tell the values apart, and none when they are all whole.
int decimalsOf(const DailyValues &values)
{
    double low = 0;
    double high = 0;
    bool whole = true;
    bool any = false;
    for (const auto &[day, value] : values) {
        low = any ? std::min(low, value) : value;
        high = any ? std::max(high, value) : value;
        whole = whole && value == std::round(value);
        any = true;
    }
    if (whole)
        return 0;
    const double range = high > low ? high - low : std::max(std::abs(high), 1e-6);
    return std::clamp(int(-std::floor(std::log10(range / 100))), 1, 8);
}

void fillLookedUp(ChartLayer &layer, Layer kind, const Project &project, Day from, Day to)
{
    const LayerText::Shown shown = LayerText::shownAs(kind);
    layer.name = LayerText::name(kind);
    layer.unit = shown.unit;
    layer.decimals = shown.decimals;
    layer.smoothed = isWeather(kind);
    if (kind == Layer::Rain) {
        layer.form = ChartLayer::Form::Bars;
        layer.smoothed = false;
    }
    if (kind == Layer::Rain || kind == Layer::Snow || kind == Layer::Cloud)
        layer.bottom = 0;
    if (kind == Layer::Cloud)
        layer.top = 100;
    if (!project.city)
        return;
    if (kind == Layer::Daylight) {
        layer.values = daylightHours(from, to, project.city->place);
        return;
    }
    const Weather *weather = weatherAt(project.weather, project.city->place);
    if (!weather)
        return;
    const auto found = weather->figures.find(kind);
    if (found == weather->figures.end())
        return;
    layer.values = between(found->second, from, to);
    for (auto &[day, value] : layer.values)
        value = value * shown.factor + shown.offset;
}

void fillFrom(ChartLayer &layer, const DataSet &set, const Reading &reading, Day from, Day to)
{
    layer.name = toQt(set.reading.name);
    if (set.reading.kind == Kind::Medication) {
        layer.form = ChartLayer::Form::Doses;
        layer.course = courseOf(set.shown(), set.reading);
        layer.byDose = set.reading.medication.byDose.value_or(false);
        DailyValues taken;
        for (const auto &[day, dose] : layer.course.days)
            taken.emplace_hint(taken.end(), day, dose.skipped == 0 ? 1 : 0);
        layer.values = between(taken, from, to);
        layer.yes = QCoreApplication::translate("ChartLayer", "Taken");
        layer.no = QCoreApplication::translate("ChartLayer", "Skipped");
        return;
    }
    DailyValues all;
    if (holdsSpans(set)) {
        all = spanDays(set.shown(), from, to);
    } else if (reading.kind == Kind::Category) {
        layer.form = ChartLayer::Form::Words;
        std::vector<std::string> words;
        all = dailyWords(set.shown(), words);
        for (const std::string &word : words)
            layer.words.append(toQt(word));
    } else if (reading.kind == Kind::YesNo && reading.detail && set.reading.asYesNo) {
        for (const auto &[day, isYes] : yesDays(set.shown(), set.reading))
            all.emplace_hint(all.end(), day, isYes ? 1 : 0);
    } else {
        all = daily(set.shown(), reading);
    }
    layer.values = between(all, from, to);
    const int gap = Series::from(all).usualGap();
    layer.longestGap = std::max(3, 2 * gap);
    if (reading.kind == Kind::YesNo) {
        layer.form = ChartLayer::Form::YesNo;
        if (!reading.yes.yes.empty() || reading.isAboutMood()) {
            layer.yes = YesNoText::yesAnswer(reading);
            layer.no = YesNoText::noAnswer(reading);
        }
    } else if (reading.kind == Kind::Mood) {
        layer.isMood = true;
        layer.bottom = -1;
        layer.top = 1;
        layer.smoothed = gap <= 2;
    } else if (reading.kind == Kind::Number) {
        layer.unit = toQt(reading.unit);
        layer.decimals = decimalsOf(layer.values);
        layer.smoothed = gap <= 2;
    }
}
}

QString ChartLayer::figure(double value) const
{
    if (form == Form::Words)
        return words.value(int(value));
    if (form == Form::YesNo || form == Form::Doses)
        return value >= 0.5 ? yes.isEmpty() ? tr("yes") : yes : no.isEmpty() ? tr("no") : no;
    if (isMood)
        return toQt(moodLevelName(moodLevel(value)));
    const QString number = QLocale().toString(value, 'f', decimals);
    return unit.isEmpty() ? number : number + u' ' + unit;
}

std::vector<DoseSpan> ChartLayer::bands() const
{
    if (!isTogether())
        return course.spans;
    // A change of dose is no break in the band. A week without its dose is one, but a day is
    // not: it has its cross, and the band would fall to pieces.
    std::vector<DoseSpan> bands;
    for (const DoseSpan &span : course.spans) {
        if (course.isDaily()) {
            if (!bands.empty() && span.first.number() <= bands.back().last.number() + 1)
                bands.back().last = span.last;
            else
                bands.push_back(span);
            continue;
        }
        for (const auto &[day, taken] : takenDays(course, span.first, span.last)) {
            if (taken == 0)
                continue;
            if (!bands.empty() && bands.back().last.number() + 1 == day.number())
                bands.back().last = day;
            else
                bands.push_back({day, day, span.amounts});
        }
    }
    return bands;
}

QString ChartLayer::nameOf(const Project &project, const ChartItem &item)
{
    if (const auto *kind = std::get_if<Layer>(&item))
        return LayerText::name(*kind);
    const DataSet *set = project.find(std::get<std::string>(item));
    return set ? toQt(set->reading.name) : QString();
}

std::optional<ChartLayer> ChartLayer::of(const Project &project, const ChartItem &item, Day from, Day to)
{
    ChartLayer layer;
    layer.item = item;
    if (const auto *kind = std::get_if<Layer>(&item)) {
        fillLookedUp(layer, *kind, project, from, to);
        return layer;
    }
    const DataSet *set = project.find(std::get<std::string>(item));
    if (!set)
        return std::nullopt;
    fillFrom(layer, *set, layerReading(*set), from, to);
    return layer;
}

std::optional<ChartLayer> ChartLayer::onItsScale(const Project &project, const ChartItem &item, Day from, Day to)
{
    auto layer = of(project, item, from, to);
    const auto *id = std::get_if<std::string>(&item);
    if (const DataSet *set = id ? project.find(*id) : nullptr; set && set->reading.asYesNo) {
        layer = ChartLayer();
        layer->item = item;
        fillFrom(*layer, *set, chartReading(*set), from, to);
    }
    return layer;
}
