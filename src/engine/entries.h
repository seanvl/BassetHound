// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"

// Entries made by hand. A value that is corrected or deleted moves to the data set's
// `replaced` list, so nothing the user had is ever thrown away. A corrected record is still
// the same one, so it keeps its id, also the one in a health app.
namespace basset {

// Puts it in its place in time. Returns that place.
std::size_t addEntry(DataSet &set, Record record);
// The records at exactly that time.
std::vector<std::size_t> entriesAt(const DataSet &set, const When &when);
// Returns the new place.
std::size_t correctEntry(DataSet &set, std::size_t place, Record record);
void deleteEntry(DataSet &set, std::size_t place);

// Ways to log it: a data set that is yes or no, a mood or a scale can go from one to
// another. Its records stay as they were written.
enum class Detail { YesNo, Levels, Scale };
// How it is logged now. Nothing if it is something else, such as hours or a note.
// What came from an app or a file is logged on its own scale, however it is shown.
std::optional<Detail> detailOf(const DataSet &set);
// Whether it can change to that. A yes or no that was written as 1 and 0 can't become a
// scale, because its answers would turn into numbers.
bool canChangeTo(const DataSet &set, Detail detail);
void changeTo(DataSet &set, Detail detail);

// Some people log other things as a medication, because a health app has no place for them.
// From then on each dose that was taken counts as one, and a skipped one as none.
void countDoses(DataSet &set);
// Whether that was done, and can be undone.
bool cameAsMedication(const DataSet &set);
void makeMedication(DataSet &set);
// Adds what was logged by hand somewhere else.
void addLogged(DataSet &set, const DataSet &logged);

}
