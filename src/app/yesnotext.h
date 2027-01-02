// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "yesno.h"

#include <QCoreApplication>
#include <QString>

// How the two sides of a yes or no are said for one thing: "Slept well", "sleep 7.4 h
// or more" or "no coffee". The user's own names come first.
class YesNoText
{
    Q_DECLARE_TR_FUNCTIONS(YesNoText)

public:
    // `rule` is complete, and its `from` is in the units that the layer is shown in.
    // `reading` is null for what the app looks up.
    YesNoText(const ChartLayer &layer, const basset::Reading *reading, const basset::YesRule &rule);

    QString rule() const; // "7.4 h or more"
    QString shortRule() const; // the same for a button
    // The plain names of the two sides: "Good days" and "Rough days", or "More steps" and
    // "Fewer steps".
    QString name(bool yes) const;
    // For a share of days: "good" in "82% good".
    QString brief(bool yes) const;
    // The share together with its days, so that it is clear what it belongs to: "75% of 197 days
    // were good".
    QString shareOfDays(const QString &percent, int days) const;
    // Whether the names speak of days themselves, as "Good days" does.
    bool namesDays() const;
    // With the figure it depends on, for a sentence: "Steps 2,000 or more".
    QString exact(bool yes) const;

    // What to call the answers to a yes or no where it is logged.
    static QString yesAnswer(const basset::Reading &reading);
    static QString noAnswer(const basset::Reading &reading);
    // A figure with no more decimals than it needs: 7.4 h, not 7.40 h.
    static QString figure(const ChartLayer &layer, double value);
    // For the middle of a sentence. Names such as CO2 stay as they are.
    static QString inSentence(const QString &text);
    // The same for a name of this row. A medication keeps its capital letter.
    QString midSentence(const QString &text) const;

private:
    enum class Way { Mood, YesNo, Number, Words };
    const ChartLayer &m_layer;
    const basset::YesRule &m_rule;
    QString numberName(bool high) const;

    Way m_way = Way::Number;
    bool m_isSpan = false;
};
