// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "yesnotext.h"

#include "convert.h"

#include <cmath>

using namespace basset;

YesNoText::YesNoText(const ChartLayer &layer, const Reading *reading, const YesRule &rule)
    : m_layer(layer)
    , m_rule(rule)
{
    if (!reading)
        return;
    m_isSpan = reading->entry == Entry::Span;
    if (reading->isAboutMood())
        m_way = Way::Mood;
    else if (reading->kind == Kind::YesNo)
        m_way = Way::YesNo;
    else if (reading->kind == Kind::Category)
        m_way = Way::Words;
    else if (reading->entry == Entry::Count && rule.from == 1 && !rule.below)
        m_way = Way::YesNo; // it happened or not
}

QString YesNoText::inSentence(const QString &text)
{
    if (text.size() > 1 && !text[1].isLower() && text[1] != u' ')
        return text;
    return text.left(1).toLower() + text.mid(1);
}

QString YesNoText::midSentence(const QString &text) const
{
    return !m_layer.course.days.empty() && text.startsWith(m_layer.name) ? text : inSentence(text);
}

QString YesNoText::figure(const ChartLayer &layer, double value)
{
    ChartLayer shorter = layer;
    for (int decimals = 0; decimals <= layer.decimals; ++decimals) {
        const double scale = std::pow(10, decimals);
        if (std::abs(std::round(value * scale) - value * scale) < 1e-6 * scale) {
            shorter.decimals = decimals;
            break;
        }
    }
    return shorter.figure(value);
}

// A medication that is shown as a yes or no.
static bool isTaken(const Reading &reading)
{
    return reading.kind == Kind::YesNo && reading.detail == Kind::Medication;
}

QString YesNoText::yesAnswer(const Reading &reading)
{
    if (!reading.yes.yes.empty())
        return toQt(reading.yes.yes);
    return reading.isAboutMood() ? tr("Happy") : isTaken(reading) ? tr("Taken") : tr("Yes");
}

QString YesNoText::noAnswer(const Reading &reading)
{
    if (!reading.yes.no.empty())
        return toQt(reading.yes.no);
    if (!reading.yes.yes.empty())
        return tr("Not %1").arg(inSentence(toQt(reading.yes.yes)));
    return reading.isAboutMood() ? tr("Not happy") : isTaken(reading) ? tr("Not taken") : tr("No");
}

QString YesNoText::rule() const
{
    if (m_isSpan)
        return tr("Dates you logged");
    if (!m_layer.course.days.empty())
        return m_layer.course.asNeeded ? tr("Only the days with a dose")
            : m_layer.course.lastsThroughOneMissed() ? tr("Allows one missed dose") : tr("Until the next dose is due");
    if (m_layer.form == ChartLayer::Form::YesNo)
        return tr("Logged as yes or no");
    if (m_way == Way::Mood) {
        const int level = int(*m_rule.from);
        return level == 1 ? tr("Above Neutral") : level == 3 ? toQt(moodLevelName(3))
                                                : tr("%1 or better").arg(toQt(moodLevelName(level)));
    }
    if (m_way == Way::Words) {
        QStringList words;
        for (const std::string &word : m_rule.words)
            words.append(toQt(word));
        return words.isEmpty() ? tr("Nothing picked") : words.join(tr(" or "));
    }
    return (m_rule.below ? tr("%1 or less") : tr("%1 or more")).arg(figure(m_layer, *m_rule.from));
}

QString YesNoText::shortRule() const
{
    if (m_isSpan)
        return tr("Your dates");
    if (!m_layer.course.days.empty())
        return m_layer.course.asNeeded ? tr("Dose days")
            : m_layer.course.lastsThroughOneMissed() ? tr("Allows 1 miss") : tr("Until next dose");
    return m_layer.form == ChartLayer::Form::YesNo ? tr("Yes or no") : rule();
}

// Which of the two sides has the higher figures.
QString YesNoText::numberName(bool high) const
{
    if (const auto *layer = std::get_if<Layer>(&m_layer.item)) {
        switch (*layer) {
        case Layer::Daylight:
            break;
        case Layer::Temperature:
            return high ? tr("Warmer") : tr("Colder");
        case Layer::Rain:
            return high ? tr("Rainy") : tr("Little or no rain");
        case Layer::Snow:
            return high ? tr("Snowy") : tr("Little or no snow");
        case Layer::Cloud:
            return high ? tr("Cloudy") : tr("Less cloudy");
        case Layer::Pressure:
            return high ? tr("High pressure") : tr("Low pressure");
        }
    }
    const QString name = inSentence(m_layer.name);
    // "Fewer steps", but "less stress".
    const bool isPlural = name.endsWith(u's') && !name.endsWith(QStringLiteral("ss"));
    static const QStringList Times{QStringLiteral("h"), QStringLiteral("hr"), QStringLiteral("hrs"), QStringLiteral("hours"),
                                   QStringLiteral("min"), QStringLiteral("minutes")};
    const bool isAmount = isPlural || name.contains(QStringLiteral("sleep"))
        || m_layer.form == ChartLayer::Form::Bars || Times.contains(m_layer.unit.toLower());
    if (!isAmount)
        return (high ? tr("High %1") : tr("Low %1")).arg(name);
    return (high ? tr("More %1") : isPlural ? tr("Fewer %1") : tr("Less %1")).arg(name);
}

QString YesNoText::name(bool yes) const
{
    if (!yes && !m_rule.no.empty())
        return toQt(m_rule.no);
    if (!m_rule.yes.empty())
        return yes ? toQt(m_rule.yes) : tr("Not %1").arg(midSentence(toQt(m_rule.yes)));
    switch (m_way) {
    case Way::Mood:
        if (m_layer.name.compare(QStringLiteral("mood"), Qt::CaseInsensitive) != 0) // there can be several
            return (yes ? tr("%1: good days") : tr("%1: rough days")).arg(m_layer.name);
        return yes ? tr("Good days") : tr("Rough days");
    case Way::YesNo:
        return yes ? m_layer.name : tr("No %1").arg(inSentence(m_layer.name));
    case Way::Words:
        return (yes ? tr("%1: %2") : tr("%1: not %2")).arg(m_layer.name, rule());
    case Way::Number:
        break;
    }
    return numberName(yes != m_rule.below);
}

QString YesNoText::brief(bool yes) const
{
    if (m_way == Way::Mood && m_rule.yes.empty() && m_rule.no.empty())
        return yes ? tr("good") : tr("rough");
    return midSentence(name(yes));
}

QString YesNoText::shareOfDays(const QString &percent, int days) const
{
    const QString share = (days == 1 ? tr("%1 of %2 day") : tr("%1 of %2 days")).arg(percent).arg(days);
    if (m_way != Way::Mood || !m_rule.yes.empty() || !m_rule.no.empty())
        return tr("%1: %2").arg(share, brief(true));
    return (days == 1 ? tr("%1 was %2") : tr("%1 were %2")).arg(share, brief(true));
}

bool YesNoText::namesDays() const
{
    return m_way == Way::Mood && m_rule.yes.empty() && m_rule.no.empty()
        && m_layer.name.compare(QStringLiteral("mood"), Qt::CaseInsensitive) == 0;
}

QString YesNoText::exact(bool yes) const
{
    if (m_way != Way::Number || !m_rule.yes.empty() || (!yes && !m_rule.no.empty()))
        return name(yes);
    if (yes)
        return tr("%1 %2").arg(m_layer.name, rule());
    return (m_rule.below ? tr("%1 over %2") : tr("%1 under %2")).arg(m_layer.name, figure(m_layer, *m_rule.from));
}
