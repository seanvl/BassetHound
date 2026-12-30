// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "dates.h"

#include "text.h"

#include <array>
#include <cstdio>

namespace basset {
namespace {
constexpr int MillisecondsPerDay = 24 * 60 * 60 * 1000;

struct Civil
{
    int year;
    int month;
    int day;
};

// The usual arithmetic for turning a day number into a date and back. It counts
// in eras of 400 years that start on March 1.
int daysFromCivil(int year, int month, int day)
{
    year -= month <= 2;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const int yearOfEra = year - era * 400;
    const int dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return era * 146097 + dayOfEra - 719468;
}

Civil civilFromDays(int number)
{
    number += 719468;
    const int era = (number >= 0 ? number : number - 146096) / 146097;
    const int dayOfEra = number - era * 146097;
    const int yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const int dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const int shifted = (5 * dayOfYear + 2) / 153;
    const int month = shifted < 10 ? shifted + 3 : shifted - 9;
    return {yearOfEra + era * 400 + (month <= 2), month, dayOfYear - (153 * shifted + 2) / 5 + 1};
}

// Steps through text from left to right.
class Scanner
{
public:
    explicit Scanner(std::string_view text) : m_rest(text) {}

    bool atEnd() const { return m_rest.empty(); }
    char peek() const { return m_rest.empty() ? '\0' : m_rest.front(); }
    bool take(char c)
    {
        if (peek() != c || atEnd())
            return false;
        m_rest.remove_prefix(1);
        return true;
    }
    bool takeAny(std::string_view characters)
    {
        return !atEnd() && characters.find(peek()) != characters.npos && take(peek());
    }
    // Skips spaces and says whether there were any.
    bool spaces()
    {
        const auto before = m_rest.size();
        while (takeAny(" \t")) { }
        return m_rest.size() != before;
    }
    // A whole number with this many digits, no more and no fewer.
    std::optional<int> number(std::size_t least, std::size_t most, std::size_t *digits = nullptr)
    {
        std::size_t length = 0;
        int value = 0;
        while (length < m_rest.size() && m_rest[length] >= '0' && m_rest[length] <= '9') {
            if (length == most)
                return std::nullopt;
            value = value * 10 + (m_rest[length++] - '0');
        }
        if (length < least)
            return std::nullopt;
        if (digits)
            *digits = length;
        m_rest.remove_prefix(length);
        return value;
    }
    // A word in small letters.
    std::string word()
    {
        std::size_t length = 0;
        while (length < m_rest.size() && ((m_rest[length] | 32) >= 'a' && (m_rest[length] | 32) <= 'z'))
            ++length;
        std::string word = lower(m_rest.substr(0, length));
        m_rest.remove_prefix(length);
        return word;
    }

private:
    std::string_view m_rest;
};

int monthNumber(const std::string &word)
{
    static constexpr std::array<std::string_view, 12> months{
        "january", "february", "march", "april", "may", "june", "july", "august", "september",
        "october", "november", "december"};
    for (std::size_t i = 0; i < months.size(); ++i) {
        if (word == months[i] || word == months[i].substr(0, 3) || (i == 8 && word == "sept"))
            return static_cast<int>(i) + 1;
    }
    return 0;
}

bool isWeekday(const std::string &word)
{
    static constexpr std::array<std::string_view, 7> days{
        "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};
    for (const auto day : days) {
        if (word == day || (word.size() >= 3 && word.size() <= 5 && startsWith(day, word)))
            return true;
    }
    return false;
}

struct TimeReading
{
    bool shaped = false; // looks like a time, whether or not there is one
    std::optional<int> milliseconds;
};

TimeReading scanTime(Scanner &scan)
{
    const auto hour = scan.number(1, 2);
    if (!hour || !scan.take(':'))
        return {};
    const auto minute = scan.number(2, 2);
    std::optional<int> second = 0;
    int thousandths = 0;
    if (minute && scan.take(':')) {
        second = scan.number(2, 2);
        if (second && scan.takeAny(".,")) {
            // Keeps three digits and drops the rest.
            int places = 0;
            while (const auto digit = scan.peek() >= '0' && scan.peek() <= '9'
                       ? std::optional(scan.peek()) : std::nullopt) {
                scan.take(*digit);
                if (places++ < 3)
                    thousandths = thousandths * 10 + (*digit - '0');
            }
            if (places == 0)
                return {};
            for (; places < 3; ++places)
                thousandths *= 10;
        }
    }
    if (!minute || !second)
        return {};

    int hours = *hour;
    Scanner ahead = scan;
    ahead.spaces();
    const std::string half = ahead.word();
    const bool dotted = (half == "a" || half == "p") && ahead.take('.') && ahead.word() == "m";
    if (half == "am" || half == "pm" || dotted) {
        ahead.take('.');
        scan = ahead;
        if (hours < 1 || hours > 12)
            return {true, std::nullopt};
        hours = hours % 12 + (half[0] == 'p' ? 12 : 0);
    }
    if (hours > 23 || *minute > 59 || *second > 59)
        return {true, std::nullopt};
    return {true, ((hours * 60 + *minute) * 60 + *second) * 1000 + thousandths};
}

struct DateReading
{
    bool shaped = false;
    std::optional<Day> day;
};

DateReading scanDate(Scanner &scan, DateOrder order, WhenReading &reading)
{
    std::size_t digits = 0;
    if (const auto first = scan.number(1, 4, &digits)) {
        const char mark = scan.peek();
        if (digits == 3)
            return {};
        if (digits == 4) { // 2026-05-05
            if (!scan.takeAny("-/."))
                return {};
            const auto month = scan.number(1, 2);
            const auto day = month && scan.take(mark) ? scan.number(1, 2) : std::nullopt;
            return day ? DateReading{true, Day::from(*first, *month, *day)} : DateReading{};
        }
        Scanner ahead = scan;
        if (ahead.takeAny("-/.")) {
            if (const auto second = ahead.number(1, 2)) { // 5/5/2026
                const auto written = ahead.take(mark) ? ahead.number(2, 4, &digits) : std::nullopt;
                if (!written || digits == 3)
                    return {};
                scan = ahead;
                const int year = digits == 4 ? *written : *written + (*written < 70 ? 2000 : 1900);
                const auto monthFirst = Day::from(year, *first, *second);
                const auto dayFirst = Day::from(year, *second, *first);
                // Dates with dots are written day first everywhere they are used.
                if (mark == '.')
                    return {true, dayFirst};
                reading.allNumbers = true;
                reading.monthFirstWorks = monthFirst.has_value();
                reading.dayFirstWorks = dayFirst.has_value();
                return {true, order == DateOrder::MonthFirst ? monthFirst : dayFirst};
            }
        }
        // 5 May 2026, 5th May 2026 or 05-May-2026
        std::string word = scan.word();
        if (word == "st" || word == "nd" || word == "rd" || word == "th")
            word.clear();
        const auto gap = [&scan] {
            bool any = scan.spaces();
            while (scan.take('-'))
                any = true;
            return scan.spaces() || any;
        };
        if (!word.empty() || !gap())
            return {};
        const int month = monthNumber(scan.word());
        scan.take('.');
        scan.take(',');
        const auto year = month && gap() ? scan.number(4, 4) : std::nullopt;
        return year ? DateReading{true, Day::from(*year, month, *first)} : DateReading{};
    }

    // May 5, 2026, perhaps with a weekday in front. "Tuesday, 5 May 2026" too.
    std::string word = scan.word();
    if (isWeekday(word) && !monthNumber(word)) {
        scan.take('.');
        scan.take(',');
        if (!scan.spaces())
            return {};
        if (scan.peek() >= '0' && scan.peek() <= '9')
            return scanDate(scan, order, reading);
        word = scan.word();
    }
    const int month = monthNumber(word);
    scan.take('.');
    if (!month || !scan.spaces())
        return {};
    const auto day = scan.number(1, 2);
    if (!day)
        return {};
    const std::string ending = scan.word();
    if (!ending.empty() && ending != "st" && ending != "nd" && ending != "rd" && ending != "th")
        return {};
    const bool comma = scan.take(',');
    if (!scan.spaces() && !comma)
        return {};
    const auto year = scan.number(4, 4);
    return year ? DateReading{true, Day::from(*year, month, *day)} : DateReading{};
}
}

std::optional<Day> Day::from(int year, int month, int day)
{
    if (year < 1 || month < 1 || month > 12 || day < 1 || day > 31)
        return std::nullopt;
    const int number = daysFromCivil(year, month, day);
    // Too many days for the month would run on into the next one.
    if (civilFromDays(number).day != day)
        return std::nullopt;
    return Day(number);
}

int Day::year() const { return civilFromDays(m_number).year; }
int Day::month() const { return civilFromDays(m_number).month; }
int Day::dayOfMonth() const { return civilFromDays(m_number).day; }

std::string Day::toString() const
{
    const Civil date = civilFromDays(m_number);
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02d", date.year, date.month, date.day);
    return buffer;
}

std::string When::toString() const
{
    if (isWholeDay())
        return day.toString();
    const int seconds = milliseconds / 1000;
    char buffer[60];
    std::snprintf(buffer, sizeof buffer, "T%02d:%02d:%02d.%03d", seconds / 3600, seconds / 60 % 60,
                  seconds % 60, milliseconds % 1000);
    return day.toString() + buffer;
}

std::optional<int> readTime(std::string_view text)
{
    Scanner scan(trimmed(text));
    const auto time = scanTime(scan);
    return scan.atEnd() ? time.milliseconds : std::nullopt;
}

WhenReading readWhen(std::string_view text, DateOrder order, const ZoneOffset &zone)
{
    WhenReading reading;
    Scanner scan(trimmed(text));
    const auto date = scanDate(scan, order, reading);
    if (!date.shaped)
        return {};

    TimeReading time;
    std::string zoneName;
    if (!scan.atEnd()) {
        const bool comma = scan.take(',');
        const bool space = scan.spaces();
        Scanner ahead = scan;
        const std::string word = ahead.word();
        if (word == "t" || (word == "at" && space))
            scan = ahead;
        else if (!word.empty() || (!space && !comma))
            return {};
        scan.spaces();
        time = scanTime(scan);
        if (!time.shaped)
            return {};
        scan.spaces();
        if (scan.takeAny("+-")) {
            // A time with an offset is already the local time of that place.
            std::size_t digits = 0;
            const auto offset = scan.number(2, 4, &digits);
            if (!offset || digits == 3 || (digits == 2 && scan.take(':') && !scan.number(2, 2)))
                return {};
        } else {
            zoneName = scan.word();
            if (!zoneName.empty() && zoneName != "z" && zoneName != "utc" && zoneName != "gmt")
                return {};
        }
        if (!scan.atEnd())
            return {};
    }

    reading.result = WhenReading::NotARealDate;
    if (!date.day || (time.shaped && !time.milliseconds))
        return reading;
    reading.result = WhenReading::Read;
    reading.when.day = *date.day;
    if (!time.shaped)
        return reading;
    reading.when.milliseconds = *time.milliseconds;
    if (!zoneName.empty() && zone) {
        const std::int64_t utc =
            static_cast<std::int64_t>(date.day->number()) * MillisecondsPerDay + *time.milliseconds;
        const std::int64_t local = utc + static_cast<std::int64_t>(zone(utc / 1000)) * 60000;
        std::int64_t day = local / MillisecondsPerDay;
        if (local % MillisecondsPerDay < 0)
            --day;
        reading.when = {Day(static_cast<int>(day)), static_cast<int>(local - day * MillisecondsPerDay)};
    }
    return reading;
}

}
