// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"

// Spans of dates, such as trips. In a data set of these, a record is one span: `when` is its
// first day, and the text is its last day, or that it is still going. Every day in a span is a
// yes, and every other day a no.
namespace basset {

inline bool holdsSpans(const DataSet &set)
{
    return set.reading.kind == Kind::YesNo && set.reading.entry == Entry::Span;
}

constexpr std::string_view StillGoing = "still going";
std::string spanText(std::optional<Day> last); // without a day, it is still going
// The last day of a span, or `until` for one that is still going. Nothing if the text says
// neither.
std::optional<Day> spanEnd(const Record &record, Day until);

// From one day to another, both included.
DailyValues spanDays(const std::vector<Record> &records, Day from, Day to);

}
