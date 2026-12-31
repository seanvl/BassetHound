// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace basset {

// A calendar day, kept as the number of days since January 1, 1970.
class Day
{
public:
    Day() = default;
    explicit Day(int number) : m_number(number) {}
    // Nothing if there is no such day, such as February 30.
    static std::optional<Day> from(int year, int month, int day);

    int number() const { return m_number; }
    int year() const;
    int month() const;
    int dayOfMonth() const;
    std::string toString() const; // 2026-05-05

    friend bool operator==(Day a, Day b) { return a.m_number == b.m_number; }
    friend bool operator!=(Day a, Day b) { return a.m_number != b.m_number; }
    friend bool operator<(Day a, Day b) { return a.m_number < b.m_number; }

private:
    int m_number = 0;
};

struct DayRange
{
    Day first;
    Day last;
};

// When something was recorded: a day, or a day and a time. It is kept as it was
// on the clock where it happened, so a day never shifts.
struct When
{
    static constexpr int WholeDay = -1;

    Day day;
    int milliseconds = WholeDay; // since midnight

    bool isWholeDay() const { return milliseconds == WholeDay; }
    std::string toString() const; // 2026-05-05 or 2026-05-05T09:30:00.000

    friend bool operator==(const When &a, const When &b)
    {
        return a.day == b.day && a.milliseconds == b.milliseconds;
    }
    // A whole day comes before the times in it.
    friend bool operator<(const When &a, const When &b)
    {
        return a.day == b.day ? a.milliseconds < b.milliseconds : a.day < b.day;
    }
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

// How many minutes the local clock is ahead of UTC, for a time in seconds since
// 1970. Used only for times that end in Z.
using ZoneOffset = std::function<int(std::int64_t)>;

// Reads dates such as 2026-05-05, 5/5/2026, 5.5.2026, May 5, 2026 and
// 5 May 2026, with or without a time.
WhenReading readWhen(std::string_view text, DateOrder order, const ZoneOffset &zone = {});

// Reads a time of day such as 9:30, 21:30:15 or 9:30 PM, in milliseconds.
std::optional<int> readTime(std::string_view text);

}
