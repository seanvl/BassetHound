// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QDate>
#include <QString>
#include <QTime>
#include <QTimeZone>

#include <optional>

// When something was recorded: a day, or a day and a time. It is kept as it was
// on the clock where it happened, so a day never shifts.
struct When
{
    QDate day;
    QTime time; // not valid for a whole day

    bool operator==(const When &other) const { return day == other.day && time == other.time; }
    bool operator<(const When &other) const;

    QString toString() const; // 2026-05-05 or 2026-05-05T09:30:00
    static When fromString(const QString &text);
};

// The order of an all-number date such as 03/04/2026.
enum class DateOrder { MonthFirst, DayFirst };

struct WhenReading
{
    enum Result { Read, Unreadable, NotARealDate };
    Result result = Unreadable;
    When when;
    // For an all-number date, whether each order gives a real date.
    bool allNumbers = false;
    bool monthFirstWorks = false;
    bool dayFirstWorks = false;
};

// Reads dates such as 2026-05-05, 5/5/2026, 5.5.2026, May 5, 2026 and
// 5 May 2026, with or without a time. A time that ends in Z is changed to `zone`.
WhenReading readWhen(const QString &text, DateOrder order,
                     const QTimeZone &zone = QTimeZone::systemTimeZone());

// Reads a time of day such as 9:30, 21:30:15 or 9:30 PM.
std::optional<QTime> readTime(const QString &text);
