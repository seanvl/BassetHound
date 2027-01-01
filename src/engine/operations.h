// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

// What can be done with the records of a data set, to get one figure for each day. That follows
// from three things: what the values are, how a record sits in time, and for numbers whether
// they add up. An operation that makes no sense for them is not offered, and gives nothing.
//
// Nothing here changes a record.
namespace basset {

// What the values are.
enum class ValueType {
    Number,
    YesNo,
    Ordered, // words with an order, such as Low, Medium, High
    Words, // words without one, such as places, and also codes
    Text, // free text
    TimeOfDay, // such as a bedtime
    Nothing // only that it happened
};

// For numbers.
enum class Adding {
    DoesNotAddUp, // weight, a price of a stock
    AddsUp, // steps, spending
    Counter // the total so far, such as an electricity meter
};

enum class Timing {
    Moment,
    WholeDay,
    Span, // see spans.h
    UntilNext // it counts until the next record, such as an interest rate
};

// A word that a value can be.
struct ListValue
{
    std::string name;
    std::optional<double> number = {}; // the one that came with it or that the user gave it
    // Open and Deferred can both be "Not fixed". A word can be in several groups.
    std::vector<std::string> groups = {};
};

// What a data set is.
struct Nature
{
    ValueType type = ValueType::Number;
    Timing timing = Timing::Moment;
    Adding adding = Adding::DoesNotAddUp; // also for the numbers of words, such as weights
    std::vector<ListValue> values = {}; // for Ordered from the lowest to the highest
    int dayStartsAt = 0; // minutes after midnight; for TimeOfDay, where its order begins
    // Whether an empty day between the first and the last record means that there was nothing.
    // Otherwise it is unknown.
    bool emptyIsNone = false;
};

enum class Operation {
    Count,
    CountDifferent, // each value once
    First,
    Last,
    MostCommon,
    Highest,
    Lowest,
    Middle,
    Average,
    Sum,
    Change, // since the last reading
    Any, // whether one of the chosen values occurs: 1 or 0
    All, // whether nothing else occurs
    Percent, // how many of the entries have a chosen value
    Inside, // whether the day is in a span: 1 or 0
    Length // of the spans that start on the day, in days
};

// Whether it makes sense for data like this.
bool fits(Operation operation, const Nature &nature);
// All that do, in the order above.
std::vector<Operation> operationsFor(const Nature &nature);

// How a value is turned into a number here. Yes is 1 and no is 0, a word is its place in
// `values`, from 0, and a time of day is in minutes after midnight. One from before dayStartsAt
// belongs to the night before, so 0:30 is 1470 if the day starts at 6 PM. Nothing if it does
// not fit. `reading` says how numbers are written.
std::optional<double> numberFor(std::string_view text, const Nature &nature, const Reading &reading);

struct DayFigures
{
    DailyValues days;
    // Days with records where the figure can't be told, such as the last one of two numbers
    // without a time, or a counter that went down because it was replaced.
    std::vector<Day> untold;
    int unread = 0; // records with a value that doesn't fit
};

// The figure for each day that has one. Records are in order of time. Any, All and Percent need
// `chosen`, which are words or groups of them. With it, Count is about those alone, and 0 on a
// day that only has others. What lasts until the next record, or until the end of a span, lasts
// up to `until` at most.
DayFigures work(Operation operation, const std::vector<Record> &records, const Nature &nature, const Reading &reading,
                Day until, const std::vector<std::string> &chosen = {});

// How often a word occurs.
struct WordCount
{
    std::string name; // as it is in the list, or else as it was written first
    int count = 0;
    bool isListed = true;
};
// The words in the list, in its order and also those that never occur, and then the ones that
// are not in it, for the user to say where they belong. Records keep the word they came with.
std::vector<WordCount> wordsIn(const std::vector<Record> &records, const Nature &nature);

// What the app knows about a data set today, in these terms. Nothing for a medication, which
// has rules of its own. The operation gives the same figures as daily(), with "yes" as what is
// chosen. Only where daily() goes by the order in a file without times, this says that the day
// can't be told.
std::optional<Nature> natureOf(const Reading &reading);
Operation operationOf(const Reading &reading);

}
