// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

// Doses of a medication: which were taken and which were skipped, and how much was taken for
// how long. A skipped dose is never mixed up with a day that has no record.
namespace basset {

// One record of a medication, such as "20 mg", "taken" or "skipped".
struct Dose
{
    bool skipped = false;
    std::optional<double> amount; // unknown when it only says that it was taken
    std::string unit;
};
// Nothing if it is not a dose. A number without a unit is in the unit of the reading, and 0
// is a skipped dose.
std::optional<Dose> readDose(std::string_view text, const Reading &reading);
// Whether the text itself says that it is about a medication, as "skipped" and "20 mg" do and
// 20 does not.
bool isClearlyDose(std::string_view text);

// How much, for each unit. Empty when it is not known.
using Amounts = std::map<std::string, double>;
std::string inWords(const Amounts &amounts); // such as "20 mg"
bool isLess(const Amounts &a, const Amounts &b); // 5 mg comes before 10 mg

struct DoseDay
{
    int taken = 0;
    int skipped = 0;
    Amounts amounts; // all doses of the day together
};

// The same dose for a while. It runs up to the day before the dose changes, also on days
// between doses.
struct DoseSpan
{
    Day first;
    Day last;
    Amounts amounts;
};

struct Course
{
    std::map<Day, DoseDay> days; // with a dose that was taken or skipped
    std::vector<Day> unmarked; // for a daily medication, days without a record
    std::vector<DoseSpan> spans;
    std::vector<Amounts> doses; // the different ones, smallest first
    int usualGap = 1; // days from one dose to the next: 1 for a daily one, 7 for a weekly one
    int late = 0; // days the next one may be late without a gap
    int lasts = 1; // days a dose counts: until the next one is due, or the one after that
    // Taken only when it was needed, so a dose counts for its own day, and none is ever missing.
    bool asNeeded = false;
    std::vector<Day> due; // the planned days, if the source says them

    bool isDaily() const { return usualGap == 1 && !asNeeded; }
    bool lastsThroughOneMissed() const { return lasts > usualGap; }
    // Whether a dose was due on that day. Without a plan, every day of a daily one is.
    bool isDue(Day day) const;
    // When the next one was due after the dose of that day. A late dose, or an early one, is
    // for the planned day closest to it, and does not move the days after that.
    Day nextDue(Day dose) const;
    // The first day when a dose doesn't count anymore, unless the next one came a little late.
    Day countsUntil(Day dose) const;
    // The place in `doses` of the dose on that day. Nothing before the first dose, after
    // the last one, and in a long break.
    std::optional<std::size_t> doseOn(Day day) const;
    // Days since the last dose that was taken, or skipped. Nothing if there was none.
    std::optional<int> sinceTaken(Day day) const;
    std::optional<int> sinceSkipped(Day day) const;
};

// The planned days that `now` has take the place of the old ones, from its first day on. What the
// source no longer has of the time before that stays.
// Without `isKnown`, the source did not say when it was due, and only the archiving changes.
void update(DosePlan &plan, const DosePlan &now, bool isKnown = true);

// Goes by the planned days if there are any, and otherwise by the usual time between the doses.
// With `reading.medication.unmarked`, the user can say what the days without a record were.
Course courseOf(const std::vector<Record> &records, const Reading &reading);

// Splits a name such as "Example 20 mg Oral Tablet", because a health app keeps each strength
// as a medication of its own. The strength is how much one dose has, and is empty when the
// name does not say it, as for a syrup. A name with two strengths stays whole.
struct NameParts
{
    std::string name;
    std::optional<double> strength;
    std::string unit;
};
// What to look for in a name.
struct MedicationNames
{
    bool join = true; // whether strengths of the same medication are one
    std::vector<std::string> units{"mg", "mcg", "IU", "mEq"}; // those that a strength has
    // Words for a liquid that is used up at once, so that its strength is the dose, and for
    // one that is poured, so that nobody knows how much it was. In small letters.
    std::vector<std::string> usedUpAtOnce;
    std::vector<std::string> poured;
};
NameParts splitMedicationName(std::string_view name, const MedicationNames &rules);

// How the measure was on days of different kinds. Each day has the place of its kind.
struct DayKinds
{
    DailyValues places;
    std::size_t count = 0;
};
// 1 on days when it was taken and 0 when not. A dose counts until the next one is due, and
// longer when that was only a little late, so a weekly one counts for its week. A day without
// a record of a daily one is left out, as nobody knows. Before the first dose, after a skipped
// or missed one, and in a long break it was not taken. A weekly one still counts through one
// skipped or missed dose, and stops when the second in a row is due.
DailyValues takenDays(const Course &course, Day from, Day to);
// 0 is a day when it was taken, and 1 one when not.
DayKinds byTaken(const Course &course, Day from, Day to);
// 0 is before the first dose, then the doses, and last the other days without one.
DayKinds byDose(const Course &course, Day from, Day to);
// 0 is the day of a skipped dose, 1 to 3 the days after it, and 4 any other day of the course.
DayKinds bySkip(const Course &course, Day from, Day to);
// 0 is the day of a dose, up to 6 days after it, and 7 for longer.
DayKinds byDaysSince(const Course &course, Day from, Day to);

}
