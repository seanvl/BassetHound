// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "yesno.h"

#include <QCoreApplication>
#include <QString>

// How yes and no are said for one thing: "Slept well", "sleep 7.4 h or more" or
// "no coffee". The user's own names come first.
class YesNoText
{
    Q_DECLARE_TR_FUNCTIONS(YesNoText)

public:
    // `rule` is complete, and its `from` is in the units that the layer is shown in.
    // `reading` is null for what the app looks up.
    YesNoText(const ChartLayer &layer, const basset::Reading *reading, const basset::YesRule &rule);

    QString title() const; // the name of its row
    QString rule() const; // "7.4 h or more"
    QString yes() const;
    QString no() const;

    // What to call the answers to a yes or no where it is logged.
    static QString yesAnswer(const basset::Reading &reading);
    static QString noAnswer(const basset::Reading &reading);
    // A figure with no more decimals than it needs: 7.4 h, not 7.40 h.
    static QString figure(const ChartLayer &layer, double value);
    // For the middle of a sentence. Names such as CO2 stay as they are.
    static QString inSentence(const QString &text);

private:
    enum class Way { Mood, YesNo, Number, Words };
    const ChartLayer &m_layer;
    const basset::YesRule &m_rule;
    Way m_way = Way::Number;
};
