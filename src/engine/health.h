// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "importer.h"
#include "pieces.h"
#include "project.h"
#include "recipe.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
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
        std::string id = {}; // the one an app gave it, such as this one. See HealthLink.
    };
    struct Asleep
    {
        Moment start;
        Moment end;
        std::string stage = "asleep"; // or "core", "deep", "REM", "in bed" or "awake"
    };
    struct Steps
    {
        Day day;
        double count = 0;
    };
    // What went into that, with a watch and a phone counted once. They start on whole hours in
    // UTC, so with a clock that is half an hour off, midnight falls inside one. The figure for a
    // whole day is the one above.
    struct StepHour
    {
        Moment start;
        double count = 0;
    };

    // One dose of a medication that the user marked. Those that were never marked are left out,
    // because they are neither taken nor skipped.
    struct Dose
    {
        Moment when;
        std::string medication; // its name, usually with the strength in it
        double quantity = 1; // such as 2 tablets
        bool skipped = false;
        std::optional<Moment> due = {}; // the planned time, if it was for one
        bool asNeeded = false; // taken without a plan
    };
    // A dose that was planned and never marked. It only says when the medication was due.
    struct Planned
    {
        Moment due;
        std::string medication;
    };
    struct Medication
    {
        std::string name;
        bool archived = false; // the user put it away there
    };

    std::vector<Mood> moods;
    std::vector<Asleep> sleep; // may overlap, as a watch and a phone both record it
    std::vector<Steps> steps; // one for each day
    std::vector<StepHour> stepHours = {};
    std::vector<Dose> doses = {};
    std::vector<Planned> planned = {};
    std::vector<Medication> medications = {};
    // False if the health app did not give the planned doses. Everything else is still right.
    bool plansKnown = true;
    Day today; // not over yet, so its sleep and steps are usually left out

    bool isEmpty() const { return moods.empty() && sleep.empty() && steps.empty() && doses.empty(); }
};

// The same draft that a file with these records would give, with a column for each kind. The
// recipe says how: which records count, which day they belong to, and how they are shown.
// Moods about a day and about a moment are one column, as people often log without noticing
// which it is. Which one each was is in `aboutDay`.
// A medication is one column, with how much was taken each time. Fills in `error` if there is
// nothing to import.
ImportDraft readHealth(const HealthRecords &records, const Recipe &recipe, FileError &error);

// The pieces behind the daily figures, by the column they belong to. Those of today are left
// out, because it is not over.
std::map<std::string, std::vector<Piece>> piecesOf(const HealthRecords &records);

}
