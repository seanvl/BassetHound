// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"

// The ID that a record has in its source, such as the number of a defect. It is a name and not
// a number: "007" and "7" are two. It tells a changed record from a new one, and two records
// that look the same apart. The same ID from another source is another record.
namespace basset {

struct IdCheck
{
    enum Result {
        Usable,
        Missing, // some rows have none
        Repeated, // it names something else, such as a test case that was run three times
    };
    Result result = Usable;
    std::string example; // the first ID that is there more than once
    int rows = 0; // those without an ID, or with one that is there more than once
};
// Whether a column can be the record ID, with one text for each row.
IdCheck checkIds(const std::vector<std::string> &ids);

struct IdRecord
{
    std::string id;
    Record record;
};

struct IdChange
{
    std::string id;
    Record ours;
    Record theirs;
};

struct IdComparison
{
    int same = 0;
    std::vector<IdRecord> added;
    std::vector<IdChange> changed; // another value, or another time
    // Not in the file. It may only cover a part, so this never means that they were deleted.
    std::vector<IdRecord> absent;
};
// Nothing if the IDs on one of the sides can't be used, because then a record could be taken for
// a change to another one. It only compares: the old values are the caller's to keep.
std::optional<IdComparison> compareById(const std::vector<IdRecord> &ours, const std::vector<IdRecord> &theirs);

}
