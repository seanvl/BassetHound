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
    if (reading->isAboutMood())
        m_way = Way::Mood;
    else if (reading->kind == Kind::YesNo)
        m_way = Way::YesNo;
    else if (reading->kind == Kind::Category)
        m_way = Way::Words;
}

QString YesNoText::inSentence(const QString &text)
{
    if (text.size() > 1 && !text[1].isLower() && text[1] != u' ')
        return text;
    return text.left(1).toLower() + text.mid(1);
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

QString YesNoText::yesAnswer(const Reading &reading)
{
    if (!reading.yes.yes.empty())
        return toQt(reading.yes.yes);
    return reading.isAboutMood() ? tr("Happy") : tr("Yes");
}

QString YesNoText::noAnswer(const Reading &reading)
{
    if (!reading.yes.no.empty())
        return toQt(reading.yes.no);
    if (!reading.yes.yes.empty())
        return tr("Not %1").arg(inSentence(toQt(reading.yes.yes)));
    return reading.isAboutMood() ? tr("Not happy") : tr("No");
}

QString YesNoText::title() const
{
    if (!m_rule.yes.empty())
        return toQt(m_rule.yes);
    return m_way == Way::Mood ? tr("Good %1").arg(inSentence(m_layer.name)) : m_layer.name;
}

QString YesNoText::rule() const
{
    if (m_layer.form == ChartLayer::Form::YesNo)
        return tr("Logged as yes");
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

QString YesNoText::yes() const
{
    if (!m_rule.yes.empty() || m_way == Way::Mood || m_way == Way::YesNo)
        return title();
    return (m_way == Way::Words ? tr("%1: %2") : tr("%1 %2")).arg(m_layer.name, rule());
}

QString YesNoText::no() const
{
    if (!m_rule.yes.empty())
        return m_rule.no.empty() ? tr("Not %1").arg(inSentence(toQt(m_rule.yes))) : toQt(m_rule.no);
    if (m_way == Way::Mood)
        return tr("Not a good %1").arg(inSentence(m_layer.name));
    if (m_way == Way::YesNo)
        return tr("No %1").arg(inSentence(m_layer.name));
    if (m_way == Way::Words)
        return tr("%1: not %2").arg(m_layer.name, rule());
    return (m_rule.below ? tr("%1 over %2") : tr("%1 under %2")).arg(m_layer.name, figure(m_layer, *m_rule.from));
}
