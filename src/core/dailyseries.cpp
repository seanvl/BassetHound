// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "dailyseries.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>

static std::optional<double> averageOf(const QList<std::optional<double>> &values,
                                       qsizetype from, qsizetype to)
{
    double sum = 0;
    int count = 0;
    for (qsizetype i = from; i <= to; ++i) {
        if (values[i]) {
            sum += *values[i];
            ++count;
        }
    }
    if (count == 0)
        return std::nullopt;
    return sum / count;
}

std::optional<double> DailySeries::average() const
{
    return averageOf(values, 0, values.size() - 1);
}

QList<std::optional<double>> DailySeries::movingAverage(int reach) const
{
    QList<std::optional<double>> result(values.size());
    for (qsizetype i = 0; i < values.size(); ++i) {
        if (values[i]) {
            result[i] = averageOf(values, std::max<qsizetype>(0, i - reach),
                                  std::min<qsizetype>(values.size() - 1, i + reach));
        }
    }
    return result;
}

int moodLevel(double value)
{
    return std::clamp(int(std::lround(value * 3.5)), -3, 3);
}

QString moodLevelName(int level)
{
    static const char *const names[] = {
        QT_TRANSLATE_NOOP("MoodLevel", "Very Unpleasant"),
        QT_TRANSLATE_NOOP("MoodLevel", "Unpleasant"),
        QT_TRANSLATE_NOOP("MoodLevel", "Slightly Unpleasant"),
        QT_TRANSLATE_NOOP("MoodLevel", "Neutral"),
        QT_TRANSLATE_NOOP("MoodLevel", "Slightly Pleasant"),
        QT_TRANSLATE_NOOP("MoodLevel", "Pleasant"),
        QT_TRANSLATE_NOOP("MoodLevel", "Very Pleasant"),
    };
    return QCoreApplication::translate("MoodLevel", names[std::clamp(level, -3, 3) + 3]);
}
