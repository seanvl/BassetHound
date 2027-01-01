// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "memorytext.h"

#include "convert.h"
#include "yesnotext.h"

#include <QLocale>

#include <cmath>

using namespace basset;

QString MemoryText::quoted(const Memory &memory)
{
    return QStringLiteral("\u201c%1\u201d").arg(toQt(memory.text));
}

QString MemoryText::leftOut(int days, const QString &about)
{
    return days == 0 ? QString()
        : days == 1  ? tr("1 day is left out, because %1 was recorded then.").arg(about)
                     : tr("%1 days are left out, because %2 was recorded then.").arg(days).arg(about);
}

QVariantMap MemoryText::of(const DataSet &measure, const Reading &reading, const Memory &memory,
                           const MemoryMatch &match, const QString &about)
{
    const bool isMood = reading.kind == Kind::Mood;
    const bool isYesNo = reading.kind == Kind::YesNo;
    const QString name = toQt(measure.reading.name);
    const QString subject = reading.isAboutMood() ? tr("your mood") : name;
    const QString words = quoted(memory);
    const Answer result = answer(match.pairs);
    const bool isUp = result.correlation.value_or(0) > 0;

    const QString found = isMood ? (isUp ? tr("Your mood was better in the time you describe as %1")
                                         : tr("Your mood was worse in the time you describe as %1"))
        : isYesNo ? (isUp ? tr("There were more days with \u201c%2\u201d in the time you describe as %1")
                          : tr("There were fewer days with \u201c%2\u201d in the time you describe as %1"))
                  : (isUp ? tr("%2 was higher in the time you describe as %1") : tr("%2 was lower in the time you describe as %1"));
    // Both at once, because the user's words can have a %1 in them too.
    const QString sentence = isMood ? found.arg(words) : found.arg(words, isYesNo ? YesNoText::yesAnswer(measure.reading) : name);
    QString said;
    switch (result.verdict) {
    case Verdict::NotEnoughData:
        said = tr("There is nothing to compare, because %1 was the same on all of these days.").arg(subject);
        break;
    case Verdict::NoClearLink:
        said = tr("No clear link between %1 and %2.").arg(subject, words);
        break;
    case Verdict::MayBeChance:
        said = tr("%1, but that could be chance.").arg(sentence);
        break;
    case Verdict::Link:
    case Verdict::StrongLink:
        said = sentence + u'.';
        break;
    }

    const QLocale locale;
    QVariantList groups;
    if (result.correlation) {
        const std::vector<Group> sides = halves(match.pairs, 0.5);
        double largest = isMood || isYesNo ? 1 : 0;
        for (const Group &side : sides)
            largest = std::max(largest, std::abs(side.average));
        for (const size_t place : {size_t(1), size_t(0)}) {
            const Group &side = sides[place];
            const QString days = side.days == 1 ? tr("1 day") : tr("%1 days").arg(side.days);
            const QString number = locale.toString(side.average, 'g', 3);
            groups.append(QVariantMap{
                {QStringLiteral("name"), place == 1 ? tr("Days you describe") : tr("Other days")},
                {QStringLiteral("days"), (place == 1 ? tr("%1, from memory") : tr("%1, nothing said")).arg(days)},
                {QStringLiteral("value"), isMood ? toQt(moodLevelName(moodLevel(side.average)))
                     : isYesNo ? tr("%1% %2").arg(std::lround(side.average * 100)).arg(YesNoText::yesAnswer(measure.reading))
                     : reading.unit.empty() ? number : number + u' ' + toQt(reading.unit)},
                {QStringLiteral("share"), largest > 0 ? side.average / largest : 0.0},
                {QStringLiteral("remembered"), place == 1}});
        }
    }
    QString rest = tr("You said nothing about the other days. That doesn't mean the opposite was true.");
    if (match.recorded > 0)
        rest += u' ' + leftOut(match.recorded, about);
    return {{QStringLiteral("verdict"), tr("Relies on memory, not on records")},
            {QStringLiteral("sentence"), said},
            {QStringLiteral("more"), tr("%1 was recorded. %2 was not, so this answer is only as good as your memory.").arg(name, words)},
            {QStringLiteral("groupsTitle"), tr("%1 in this comparison").arg(name)},
            {QStringLiteral("groups"), groups},
            {QStringLiteral("groupsNote"), isMood ? tr("The upright line is Neutral. Bars to the right are better.") : QString()},
            {QStringLiteral("fromMiddle"), isMood},
            {QStringLiteral("rest"), rest}};
}
