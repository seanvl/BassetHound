// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "importer.h"
#include "project.h"

#include <cstdint>
#include <vector>

namespace basset {

// What a health app on the device has, before it is tidied up. Nothing here depends on
// Apple, so another source of health data can fill it in too.
struct HealthRecords
{
    // A moment as the health app gives it: milliseconds since 1970, and how many minutes
    // the clock where it was recorded was ahead of UTC.
    struct Moment
    {
        std::int64_t utc = 0;
        int offset = 0;
    };
    struct Mood
    {
        Moment when;
        double value = 0; // from -1 (Very Unpleasant) to 1 (Very Pleasant)
        bool wholeDay = false; // how the day was, not how one moment was
    };
    struct Asleep
    {
        Moment start;
        Moment end;
    };
    struct Steps
    {
        Day day;
        double count = 0;
    };

    std::vector<Mood> moods;
    std::vector<Asleep> sleep; // may overlap, as a watch and a phone both record it
    std::vector<Steps> steps; // one for each day
    Day today; // not over yet, so its sleep and steps are left out

    bool isEmpty() const { return moods.empty() && sleep.empty() && steps.empty(); }
};

// The same draft that a file with these records would give, with a column for each kind.
// Moods about a day and about a moment are one column, as people often log without noticing
// which it is. Which one each was is in `aboutDay`.
// Sleep belongs to the day the user woke up: a night runs from 6 PM to 6 PM. Fills in
// `error` if there is nothing to import.
ImportDraft readHealth(const HealthRecords &records, FileError &error);

// The first test version kept moods about a day and about a moment as two data sets. This
// makes them the one that readHealth() gives now, with every record. False if there was
// nothing to change.
bool joinHealthMoods(Project &project);

}
