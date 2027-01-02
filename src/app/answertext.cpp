// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "answertext.h"

#include "spans.h"

#include "convert.h"
#include "groups.h"
#include "layertext.h"
#include "link.h"
#include "medicationtext.h"
#include "words.h"
#include "yesnotext.h"

#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <numeric>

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

std::vector<QString> AnswerText::groupNames(const Reading &reading)
{
    if (reading.kind == Kind::YesNo)
        return {YesNoText::noAnswer(reading), YesNoText::yesAnswer(reading)};
    if (reading.kind == Kind::Mood)
        return {tr("Worst mood"), tr("In between"), tr("Best mood")};
    return {tr("Lowest"), tr("In between"), tr("Highest")};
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

// The category with the highest average, if it was there on enough days to count.
static size_t mostIn(const std::vector<Group> &groups)
{
    constexpr int EnoughDays = 5;
    size_t most = 0;
    for (size_t i = 0; i < groups.size(); ++i) {
        const bool counts = groups[i].days >= EnoughDays;
        const bool mostCounts = groups[most].days >= EnoughDays;
        if (groups[i].days > 0 && (counts != mostCounts ? counts : groups[most].days == 0 || groups[i].average > groups[most].average))
            most = i;
    }
    return most;
}

// How several values on one day became one, for the end of a sentence.
static QString howCombined(const Reading &reading)
{
    static const QString numbers[] = {AnswerText::tr("their average"), AnswerText::tr("their total"),
                                      AnswerText::tr("the first one"), AnswerText::tr("the last one"),
                                      AnswerText::tr("the highest"), AnswerText::tr("the lowest")};
    const Combine how = combineOf(reading);
    if (reading.kind != Kind::YesNo || how == Combine::First)
        return numbers[int(how)];
    if (how == Combine::Last)
        return AnswerText::tr("the last one, or a yes if there was one and no times are known");
    return how == Combine::Highest ? AnswerText::tr("a yes if there was one")
        : how == Combine::Lowest   ? AnswerText::tr("a yes only if all of them were") : numbers[int(how)];
}

QVariantMap AnswerText::of(const Project &project, const DataSet &set, const ChartLayer &shown, const Series &series,
                           bool asGroups)
{
    const Reading reading = asGroups ? set.reading.asMood() : measureReading(set);
    const auto *lookedUp = std::get_if<Layer>(&shown.item);
    const DataSet *data = lookedUp ? nullptr : project.find(std::get<std::string>(shown.item));
    const bool inWordsOnly = shown.form == ChartLayer::Form::Words;
    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const Matched matched = match(measureDays(project, set, reading), shown.values, from, to);
    const auto categories = inWordsOnly ? byCategory(matched.pairs, size_t(shown.words.size())) : std::vector<Group>();
    const auto present = int(std::count_if(categories.begin(), categories.end(), [](const Group &group) { return group.days > 0; }));
    const Answer result = inWordsOnly ? answer(matched.pairs, categories)
                                      : answer(matched.pairs);
    const LayerWords layerWords = lookedUp ? wordsFor(*lookedUp)
        : wordsFor(layerReading(*data), inWordsOnly && present ? shown.words[qsizetype(mostIn(categories))].toStdString() : std::string());
    const AnswerWords words = inWords(result, reading, layerWords);

    const bool isMood = reading.kind == Kind::Mood && !asGroups;
    const bool isYesNo = reading.kind == Kind::YesNo;
    const QString best = asGroups ? toQt(reading.groups.front().name) : QString();
    const QLocale locale;
    const QString name = toQt(set.reading.name);
    const QString city = project.city ? toQt(project.city->name) : QString();

    const auto inDays = [](int count) {
        return count == 1 ? tr("1 day") : tr("%1 days").arg(count);
    };

    // How the measure was on the shortest, middle and longest days, or the like.
    // Rain and snow count from 1 mm and 1 cm, because NASA's figures cover a wide
    // area and are seldom exactly zero.
    // In the user's own groups, that is the share of days in the best one.
    std::vector<Pair> pairs = matched.pairs;
    if (asGroups) {
        for (Pair &pair : pairs)
            pair.first = groupOf(reading.groups, pair.first) == 0 ? 1 : 0;
    }
    QVariantList groups;
    if (result.moreNeeded == 0 && result.correlation) {
        std::vector<Group> split;
        std::vector<QString> names;
        if (inWordsOnly) {
            const auto categories = byCategory(pairs, size_t(shown.words.size()));
            // Those with the most days, and the highest average of them at the top.
            constexpr size_t MostShown = 8;
            std::vector<size_t> order(categories.size());
            std::iota(order.begin(), order.end(), size_t(0));
            std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return categories[a].days > categories[b].days; });
            order.resize(std::min(order.size(), MostShown));
            std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return categories[a].average < categories[b].average; });
            for (const size_t place : order) {
                split.push_back(categories[place]);
                names.push_back(shown.words[qsizetype(place)]);
            }
        } else if (shown.form == ChartLayer::Form::YesNo) {
            split = halves(pairs, 0.5);
            names = groupNames(layerReading(*data));
        } else if (lookedUp) {
            const bool inHalves = *lookedUp == Layer::Rain || *lookedUp == Layer::Snow;
            split = inHalves ? halves(pairs, LayerText::shownAs(*lookedUp).factor) : thirds(pairs);
            names = groupNames(*lookedUp);
        } else {
            split = thirds(pairs);
            names = groupNames(layerReading(*data));
        }
        double largest = isMood || isYesNo || asGroups ? 1 : 0;
        for (const Group &group : split)
            largest = std::max(largest, std::abs(group.average));
        for (size_t i = split.size(); i-- > 0;) {
            const Group &group = split[i];
            if (group.days == 0)
                continue;
            const QString number = asGroups ? tr("%1%").arg(std::lround(group.average * 100))
                : isYesNo ? tr("%1% %2").arg(std::lround(group.average * 100)).arg(YesNoText::yesAnswer(reading))
                                           : locale.toString(group.average, 'g', 3);
            const QString unit = asGroups ? QString() : toQt(reading.unit);
            groups.append(QVariantMap{
                {QStringLiteral("name"), names[i]},
                {QStringLiteral("days"), inDays(group.days)},
                {QStringLiteral("value"), isMood ? toQt(moodLevelName(moodLevel(group.average)))
                                                 : unit.isEmpty() ? number : number + u' ' + unit},
                {QStringLiteral("share"), largest > 0 ? group.average / largest : 0.0}});
        }
    }

    const auto date = [&locale](Day day) {
        return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy"));
    };
    QStringList how;
    if (result.correlation && inWordsOnly)
        how.append(tr("How much %1 differed from one %2 to another (correlation ratio): %3, where 0 is not at "
                      "all and 1 means that nothing else changed it.")
                       .arg(name, shown.name, locale.toString(*result.correlation, 'f', 2)));
    else if (result.correlation)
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
        how.append(lookedUp ? tr("Also left out: %1 with a record but no weather.").arg(inDays(waiting)) + u' '
                                  + LayerText::delay(*lookedUp)
                            : tr("Also left out: %1 with a record but nothing for %2.").arg(inDays(waiting), shown.name));
    }
    if (set.reading.kind == Kind::Medication) {
        how.append(MedicationText::whenTaken(courseOf(set.shown(), set.reading)));
        how.append(tr("Several doses in one day are one daily total."));
    } else if (holdsSpans(set)) {
        how.append(tr("Every day of %1 counts as a yes, and all other days as a no.").arg(name));
    } else if (set.reading.kind == Kind::Category) {
        how.append(tr("When %1 was recorded several times in a day, the app used the last one.").arg(name));
    } else {
        how.append(tr("When %1 was recorded several times in a day, the app used %2.")
                       .arg(name, howCombined(reading)));
    }
    if (inWordsOnly)
        how.append(tr("When %1 was recorded several times in a day, the app used the last one.").arg(shown.name));
    else if (data && holdsSpans(*data))
        how.append(tr("Every day of %1 counts as a yes, and all other days as a no.").arg(shown.name));
    else if (data)
        how.append(tr("When %1 was recorded several times in a day, the app used %2.")
                       .arg(shown.name, howCombined(layerReading(*data))));
    for (const DataSet *one : {&set, data}) {
        if (one && one->reading.canBeNone() && one->reading.medication.unmarked == Unmarked::Skipped)
            how.append(tr("You said that there was no %1 on days without an entry, so those count too, from its first entry to its last one.")
                           .arg(toQt(one->reading.name)));
    }
    if (isMood)
        how.append(tr("The exact values were compared, not the seven names."));
    if (asGroups)
        how.append(tr("The exact values decide whether there is a link, however you group them."));
    QString credit;
    if (lookedUp && *lookedUp == Layer::Daylight) {
        how.append(tr("Daylight is from sunrise to sunset in %1, worked out on this device.").arg(city));
    } else if (lookedUp) {
        const Layer layer = *lookedUp;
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
            {QStringLiteral("groupsTitle"), lookedUp ? groupsTitle(*lookedUp).arg(name) : tr("%1 by %2").arg(name, shown.name)},
            {QStringLiteral("groups"), groups},
            {QStringLiteral("groupsNote"), asGroups ? tr("Share of days in your group \u201c%1\u201d.").arg(best)
                 : isMood ? tr("The upright line is Neutral. Bars to the right are better.") : QString()},
            {QStringLiteral("fromMiddle"), isMood},
            {QStringLiteral("credit"), credit},
            {QStringLiteral("how"), how.join(u' ')}};
}
