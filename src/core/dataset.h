// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dailyseries.h"
#include "when.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

// What a column of values is.
enum class Kind { Mood, Number, YesNo, Category, Note, LeaveOut };

// How several values on one day become one.
enum class Combine { Average, Total, First, Last, Highest, Lowest };

// The choices that say how a data set is read and shown. They can change at any
// time, because the records keep the values as they were written.
struct Reading
{
    QString name;
    QString unit;
    Kind kind = Kind::Number;
    Combine combine = Combine::Average;
    double low = -1; // the number that means Very Unpleasant
    double high = 1; // the number that means Very Pleasant
    bool decimalComma = false; // 7,5 means seven and a half

    bool canBeCharted() const { return kind == Kind::Mood || kind == Kind::Number; }

    std::optional<double> number(const QString &text) const;
    // Mood from -1 to 1, from a level name or a number on the scale.
    std::optional<double> mood(const QString &text) const;
    static std::optional<bool> yesNo(const QString &text);
    // The number to chart for a value, or nothing if it does not fit the kind.
    std::optional<double> value(const QString &text) const;
};

struct Record
{
    When when;
    QString text;
};

struct DataSet
{
    QString id;
    Reading reading;
    QString source; // the name of the file it came from
    QList<Record> records; // in order of time

    // One value per day, from the first day with a value to the last.
    DailySeries daily() const;

    QJsonObject toJson() const;
    static std::optional<DataSet> fromJson(const QJsonObject &json);
};

// The level of a name such as "Slightly Pleasant", from -3 to 3.
std::optional<int> moodLevelFromName(const QString &name);
