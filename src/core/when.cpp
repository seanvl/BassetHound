// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "when.h"

#include <QDateTime>
#include <QRegularExpression>

bool When::operator<(const When &other) const
{
    if (day != other.day)
        return day < other.day;
    if (time.isValid() != other.time.isValid())
        return !time.isValid();
    return time.isValid() && time < other.time;
}

QString When::toString() const
{
    const QString date = day.toString(Qt::ISODate);
    return time.isValid() ? date + u'T' + time.toString(Qt::ISODateWithMs) : date;
}

When When::fromString(const QString &text)
{
    return {QDate::fromString(text.left(10), Qt::ISODate),
            text.size() > 11 ? QTime::fromString(text.mid(11), Qt::ISODateWithMs) : QTime()};
}

std::optional<QTime> readTime(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral(R"(^(\d{1,2}):(\d{2})(?::(\d{2})(?:[.,](\d{1,9}))?)?\s*([ap])?(\.?m\.?)?$)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(text.trimmed());
    if (!match.hasMatch() || match.captured(5).isEmpty() != match.captured(6).isEmpty())
        return std::nullopt;
    int hour = match.captured(1).toInt();
    if (!match.captured(5).isEmpty()) {
        if (hour < 1 || hour > 12)
            return std::nullopt;
        hour = hour % 12 + (match.captured(5).toLower() == u"p" ? 12 : 0);
    }
    const int ms = match.captured(4).leftJustified(3, u'0', true).toInt();
    const QTime time(hour, match.captured(2).toInt(), match.captured(3).toInt(), ms);
    return time.isValid() ? std::optional(time) : std::nullopt;
}

static int monthNumber(const QString &name)
{
    static const QStringList months{
        QStringLiteral("january"), QStringLiteral("february"), QStringLiteral("march"),
        QStringLiteral("april"), QStringLiteral("may"), QStringLiteral("june"),
        QStringLiteral("july"), QStringLiteral("august"), QStringLiteral("september"),
        QStringLiteral("october"), QStringLiteral("november"), QStringLiteral("december")};
    const QString wanted = name.toLower();
    for (int i = 0; i < months.size(); ++i) {
        if (wanted == months[i] || wanted == months[i].left(3) || (i == 8 && wanted == u"sept"))
            return i + 1;
    }
    return 0;
}

WhenReading readWhen(const QString &text, DateOrder order, const QTimeZone &zone)
{
    // The date, then optionally a time, then optionally a time zone.
    static const QString rest = QStringLiteral(
        R"((?:(?:\s*T\s*|,?\s+(?:at\s+)?)(\d{1,2}:\d{2}(?::\d{2}(?:[.,]\d{1,9})?)?(?:\s*[ap]\.?m\.?)?))"
        R"(\s*(Z|UTC|GMT|[+-]\d{2}:?\d{2})?)?$)");
    static const auto make = [](const char *date) {
        return QRegularExpression(QLatin1String(date) + rest, QRegularExpression::CaseInsensitiveOption);
    };
    static const QRegularExpression yearFirst = make(R"(^(\d{4})([-/.])(\d{1,2})\2(\d{1,2}))");
    static const QRegularExpression numbers = make(R"(^(\d{1,2})([-/.])(\d{1,2})\2(\d{4}|\d{2}))");
    static const QRegularExpression monthName =
        make(R"(^(?:[a-z]{3,9},?\s+)?([a-z]{3,9})\.?\s+(\d{1,2})(?:st|nd|rd|th)?,?\s+(\d{4}))");
    static const QRegularExpression dayMonthName =
        make(R"(^(?:[a-z]{3,9},?\s+)?(\d{1,2})(?:st|nd|rd|th)?[\s-]+([a-z]{3,9})\.?,?[\s-]+(\d{4}))");

    WhenReading reading;
    const QString wanted = text.trimmed();
    QRegularExpressionMatch match;
    QDate day;
    int next = 0; // the first capture after the date

    if (match = yearFirst.match(wanted); match.hasMatch()) {
        day = QDate(match.captured(1).toInt(), match.captured(3).toInt(), match.captured(4).toInt());
        next = 5;
    } else if (match = numbers.match(wanted); match.hasMatch()) {
        const int a = match.captured(1).toInt();
        const int b = match.captured(3).toInt();
        int year = match.captured(4).toInt();
        if (match.captured(4).size() == 2)
            year += year < 70 ? 2000 : 1900;
        // Dates with dots are written day first everywhere they are used.
        if (match.captured(2) == u".") {
            day = QDate(year, b, a);
        } else {
            reading.allNumbers = true;
            reading.monthFirstWorks = QDate::isValid(year, a, b);
            reading.dayFirstWorks = QDate::isValid(year, b, a);
            day = order == DateOrder::MonthFirst ? QDate(year, a, b) : QDate(year, b, a);
        }
        next = 5;
    } else if (match = monthName.match(wanted); match.hasMatch() && monthNumber(match.captured(1))) {
        day = QDate(match.captured(3).toInt(), monthNumber(match.captured(1)), match.captured(2).toInt());
        next = 4;
    } else if (match = dayMonthName.match(wanted);
               match.hasMatch() && monthNumber(match.captured(2))) {
        day = QDate(match.captured(3).toInt(), monthNumber(match.captured(2)), match.captured(1).toInt());
        next = 4;
    } else {
        return reading;
    }

    reading.result = WhenReading::NotARealDate;
    if (!day.isValid())
        return reading;
    QTime time;
    if (!match.captured(next).isEmpty()) {
        const auto read = readTime(match.captured(next));
        if (!read)
            return reading;
        time = *read;
        // A time with an offset is already the local time of that place.
        const QString offset = match.captured(next + 1).toUpper();
        if (offset == u"Z" || offset == u"UTC" || offset == u"GMT") {
            const QDateTime local = QDateTime(day, time, Qt::UTC).toTimeZone(zone);
            day = local.date();
            time = local.time();
        }
    }
    reading.when = {day, time};
    reading.result = WhenReading::Read;
    return reading;
}
