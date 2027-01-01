// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "link.h"
#include "medication.h"
#include "project.h"

// How a measure was in the hours after a dose. Each value that has a time goes with the last
// dose taken before it, and the values are grouped by how much that dose was. An average for
// the day would hide it: a good morning after one dose and a flat evening after another make
// one fair day.
namespace basset {

// Values after the same amount.
struct AfterAmount
{
    Amounts amounts; // of one dose; empty when it is not known
    double average = 0; // where the values after one dose count as one, which is their average
    int doses = 0; // that have a value after them
    int values = 0;
    int minutes = 0; // from the dose to the value, for the one in the middle
};

// The doses of one part of the day.
struct AfterPart
{
    std::vector<AfterAmount> amounts; // smallest first
    std::vector<Pair> pairs; // one for each dose: the average after it, and its place in `amounts`
};

struct AfterDose
{
    // A dose in the morning is never compared with one later in the day, because a morning and
    // an evening can differ for other reasons.
    AfterPart morning;
    AfterPart later;

    // Values that go with no dose.
    int wholeDay = 0; // about a day, or without a time
    int noDose = 0; // no dose in the hours before, or none at all yet
    int sameTime = 0; // at the time of a dose, so nobody knows which came first
    int noTime = 0; // a dose that may have been the last one has no time

    // Whether there are doses with a time and values with a time at all. Otherwise there is
    // nothing to say, whatever the user chooses.
    bool isPossible = false;
    int used() const;
    int leftOut() const { return wholeDay + noDose + sameTime + noTime; }
};

// From one day to another, both included, for the values. The dose before the first one can be
// from the day before. `choices` has how many hours count, and when the morning ends. Skipped
// doses are not doses here. All times are those on the clock where the user was, so around
// a flight to another time zone the hours can be off.
AfterDose afterDose(const DataSet &measure, const Reading &reading, const DataSet &medication,
                    const AfterChoices &choices, Day from, Day to);

}
