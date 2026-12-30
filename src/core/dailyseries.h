// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

// One value per day. Mood goes from -1 (very unpleasant) to 1 (very pleasant).
// A day without a record has no value; it is never treated as zero.
struct DailySeries
{
    QDate firstDay;
    QList<std::optional<double>> values;

    QDate dayAt(qsizetype index) const { return firstDay.addDays(index); }
    std::optional<double> average() const;

    // The usual number of days from one record to the next: 1 for a daily
    // record, about 30 for a monthly one.
    int usualGap() const;

    // The average of the recorded days within `reach` days either side of each
    // day. Days without a record of their own stay empty.
    QList<std::optional<double>> movingAverage(int reach) const;
};

// The seven named levels, from -3 (Very Unpleasant) to 3 (Very Pleasant).
int moodLevel(double value);
QString moodLevelName(int level);
