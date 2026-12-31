// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dates.h"

#include <QDate>
#include <QString>

// Between the engine's plain C++ and Qt.
inline QString toQt(std::string_view text)
{
    return QString::fromUtf8(text.data(), qsizetype(text.size()));
}

inline QDate toQt(basset::Day day)
{
    constexpr qint64 January1970 = 2440588; // as Qt counts days
    return QDate::fromJulianDay(January1970 + day.number());
}

inline basset::Day fromQt(QDate date)
{
    return basset::Day(int(date.toJulianDay() - toQt(basset::Day(0)).toJulianDay()));
}
