// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "medication.h"
#include "project.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <optional>

// One thing below the main measure, ready to draw and to compare: daylight, weather or
// one of the project's data sets. It hides from the chart where the figures come from.
struct ChartLayer
{
    Q_DECLARE_TR_FUNCTIONS(ChartLayer)

public:
    enum class Form {
        Line,
        Bars, // a total for each day
        YesNo, // 1 and 0
        Doses, // of a medication: `course` says when and how much
        Words, // a category, where each value is a place in `words`
    };

    basset::ChartItem item;
    QString name;
    Form form = Form::Line;
    bool isMood = false; // from -1 to 1
    bool smoothed = false; // jumps from day to day, so a long range shows the average
    int longestGap = 1; // the line goes on over this many days
    int decimals = 0;
    QString unit;
    QString yes; // the user's own words for a yes or no
    QString no;
    std::optional<double> bottom; // where its scale has to start and end
    std::optional<double> top;
    QStringList words;
    basset::DailyValues values;
    // For a medication. Its values are 1 on a day when the dose was taken, and 0 when one
    // was skipped.
    basset::Course course;
    bool byDose = false; // each dose apart, and not only taken or not

    // Whether there are several doses, so that they can be shown apart.
    bool hasSeveralDoses() const { return course.doses.size() > 1; }
    bool isTogether() const { return !hasSeveralDoses() || !byDose; }
    // What the chart shades: how long each dose was taken, or all of them together.
    std::vector<basset::DoseSpan> bands() const;

    bool isWeather() const { return basset::isWeather(item); }
    // A value in words, such as "8.5 h", "yes" or "Slightly Pleasant".
    QString figure(double value) const;

    // With the figures from one day to another, both included. Nothing if there is no
    // such data set. Without a city, daylight and weather have no figures.
    static std::optional<ChartLayer> of(const basset::Project &project, const basset::ChartItem &item,
                                        basset::Day from, basset::Day to);
    // The same, but what is shown as yes or no comes on its own scale, for choosing where
    // yes starts.
    static std::optional<ChartLayer> onItsScale(const basset::Project &project, const basset::ChartItem &item,
                                                basset::Day from, basset::Day to);
    // The name alone, which needs no calculation.
    static QString nameOf(const basset::Project &project, const basset::ChartItem &item);
};
