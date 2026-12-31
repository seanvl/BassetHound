// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "spans.h"

#include <algorithm>

namespace basset {

std::string spanText(std::optional<Day> last)
{
    return last ? last->toString() : std::string(StillGoing);
}

std::optional<Day> spanEnd(const Record &record, Day until)
{
    if (record.text == StillGoing)
        return std::max(record.when.day, until);
    const auto read = readWhen(record.text, DateOrder::MonthFirst);
    if (read.result != WhenReading::Read || read.when.day < record.when.day)
        return std::nullopt;
    return read.when.day;
}

DailyValues spanDays(const std::vector<Record> &records, Day from, Day to)
{
    DailyValues days;
    for (int day = from.number(); day <= to.number(); ++day)
        days.emplace_hint(days.end(), Day(day), 0);
    for (const Record &record : records) {
        const auto last = spanEnd(record, to);
        if (!last)
            continue;
        const int end = std::min(last->number(), to.number());
        for (int day = std::max(record.when.day.number(), from.number()); day <= end; ++day)
            days[Day(day)] = 1;
    }
    return days;
}

}
