// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "answertext.h"

#include "convert.h"
#include "layertext.h"
#include "link.h"
#include "words.h"

#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <cmath>

using namespace basset;

std::vector<QString> AnswerText::groupNames(Layer layer)
{
    const QString middle = tr("In between");
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return {tr("Coldest days"), middle, tr("Warmest days")};
    case Layer::Rain:
        return {tr("Dry days"), tr("Wet days")};
    case Layer::Snow:
        return {tr("No snow"), tr("Snow")};
    case Layer::Cloud:
        return {tr("Clearest days"), middle, tr("Cloudiest days")};
    case Layer::Pressure:
        return {tr("Lowest"), middle, tr("Highest")};
    }
    return {tr("Shortest days"), middle, tr("Longest days")};
}

QString AnswerText::groupsTitle(Layer layer)
{
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return tr("%1 by temperature");
    case Layer::Rain:
        return tr("%1 on dry and wet days");
    case Layer::Snow:
        return tr("%1 with and without snow");
    case Layer::Cloud:
        return tr("%1 by cloud cover");
    case Layer::Pressure:
        return tr("%1 by air pressure");
    }
    return tr("%1 by length of day");
}

QVariantMap AnswerText::of(const Project &project, const DataSet &set, Layer layer, const Series &series,
                           const DailyValues &other)
{
    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const Matched matched = match(daily(set.records, set.reading), other, from, to);
    const Answer result = answer(matched.pairs, pearson(matched.pairs));
    const AnswerWords words = inWords(result, set.reading, wordsFor(layer));

    const bool isMood = set.reading.kind == Kind::Mood;
    const QLocale locale;
    const QString name = toQt(set.reading.name);
    const QString city = toQt(project.city->name);

    const auto inDays = [](int count) {
        return count == 1 ? tr("1 day") : tr("%1 days").arg(count);
    };

    // How the measure was on the shortest, middle and longest days, or the like.
    // Rain and snow count from 1 mm and 1 cm, because NASA's figures cover a wide
    // area and are seldom exactly zero.
    QVariantList groups;
    if (result.moreNeeded == 0 && result.correlation) {
        const bool inHalves = layer == Layer::Rain || layer == Layer::Snow;
        const auto split = inHalves ? halves(matched.pairs, LayerText::shownAs(layer).factor) : thirds(matched.pairs);
        const auto names = groupNames(layer);
        double largest = isMood ? 1 : 0;
        for (const Group &group : split)
            largest = std::max(largest, std::abs(group.average));
        for (size_t i = split.size(); i-- > 0;) {
            const Group &group = split[i];
            if (group.days == 0)
                continue;
            const QString number = locale.toString(group.average, 'g', 3);
            const QString unit = toQt(set.reading.unit);
            groups.append(QVariantMap{
                {QStringLiteral("name"), names[i]},
                {QStringLiteral("days"), inDays(group.days)},
                {QStringLiteral("value"), isMood ? toQt(moodLevelName(moodLevel(group.average)))
                                                 : unit.isEmpty() ? number : number + u' ' + unit},
                {QStringLiteral("share"), largest > 0 ? group.average / largest : 0.0}});
        }
    }

    static const QString combined[] = {tr("their average"), tr("their total"), tr("the first one"),
                                       tr("the last one"), tr("the highest"), tr("the lowest")};
    const auto date = [&locale](Day day) {
        return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy"));
    };
    QStringList how;
    if (result.correlation)
        how.append(tr("Correlation (Pearson, day by day): %1, where 0 is no link and 1 or \u22121 is a "
                      "perfect one.").arg(locale.toString(*result.correlation, 'f', 2).replace(u'-', QChar(0x2212))));
    how.append(tr("Based on %1 from %2 to %3.").arg(inDays(result.days), date(from), date(to)));
    const auto recorded = std::count_if(series.values.begin(), series.values.end(),
                                        [](const auto &value) { return value.has_value(); });
    if (const int skipped = int(series.values.size()) - int(recorded)) {
        how.append(tr("Left out: %1 with no record. Days you skipped may have been different from the "
                      "ones you recorded.").arg(inDays(skipped)));
    }
    if (const int waiting = int(recorded) - result.days) {
        how.append(tr("Also left out: %1 with a record but no weather.").arg(inDays(waiting)) + u' '
                   + LayerText::delay(layer));
    }
    how.append(tr("When %1 was recorded several times in a day, the app used %2.")
                   .arg(name, combined[int(set.reading.combine)]));
    if (isMood)
        how.append(tr("The exact values were compared, not the seven names."));
    QString credit;
    if (layer == Layer::Daylight) {
        how.append(tr("Daylight is from sunrise to sunset in %1, worked out on this device.").arg(city));
    } else {
        const Weather &weather = *weatherAt(project.weather, project.city->place);
        if (layer == Layer::Rain)
            how.append(tr("A wet day has at least %1 of rain or melted snow.").arg(LayerText::figure(layer, LayerText::shownAs(layer).factor)));
        else if (layer == Layer::Snow)
            how.append(tr("A day counts as snow when at least %1 lies on the ground.").arg(LayerText::figure(layer, LayerText::shownAs(layer).factor)));
        // The reference that NASA asks for: the service, its version and the date.
        how.append(tr("The weather was obtained from the NASA Langley Research Center's POWER Project, "
                      "funded by the NASA Earth Science Division (Daily %1, on %2). NASA improves its "
                      "figures for a few months, so a recent result can change slightly.")
                       .arg(toQt(weather.version), date(weather.asked)));
        credit = tr("Weather from NASA POWER. It describes a wide area around %1, not one street.")
                     .arg(city.section(u',', 0, 0));
    }

    return {{QStringLiteral("verdict"), toQt(words.verdict)},
            {QStringLiteral("sentence"), toQt(words.sentence)},
            {QStringLiteral("more"), toQt(words.more)},
            {QStringLiteral("groupsTitle"), groupsTitle(layer).arg(name)},
            {QStringLiteral("groups"), groups},
            {QStringLiteral("fromMiddle"), isMood},
            {QStringLiteral("credit"), credit},
            {QStringLiteral("how"), how.join(u' ')}};
}
