// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dates.h"

#include <cstdint>
#include <string>
#include <vector>

// The smaller pieces that a figure for a day is made of, such as each stretch of sleep. They
// are kept next to those figures, so that another project can work out its days in another way,
// also when the source no longer has them.
namespace basset {

struct Piece
{
    std::int64_t start = 0; // in milliseconds since 1970, in UTC
    std::int64_t end = 0;
    int zone = 0; // how many minutes the clock there was ahead of UTC
    std::string value; // such as "deep" for sleep, or a count
    std::int64_t id = 0; // given by My data

    Day day() const; // when it started, on the clock there
};

// What a new look at a source changes.
struct PieceChanges
{
    std::vector<Piece> added;
    std::vector<std::int64_t> gone; // the ids of those that gave way
};

// `now` is all that the source has. Where it has nothing at all anymore, the old pieces stay,
// because a source can lose what the user still wants to keep. A zone stays as it was first:
// without one in the record, the source gives the one where the device is now.
PieceChanges comparePieces(const std::vector<Piece> &before, const std::vector<Piece> &now);

}
