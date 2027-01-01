// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "names.h"

#include "check.h"

using namespace basset;
using List = std::vector<std::string>;

int main()
{
    CHECK(sharedStarts({"Living room light", "Living room noise", "Hall light", "hall noise", "Mood"})
          == List({"Living room", "Living room", "Hall", "Hall", ""}));
    // The start that most of them share counts, and not a longer one of a few.
    CHECK(sharedStarts({"Bed light top", "Bed light low", "Bed noise", "Mood"}) == List({"Bed", "Bed", "Bed", ""}));
    CHECK(sharedStarts({"hall_light", "hall_noise", "attic.light", "attic.noise"})
          == List({"hall", "hall", "attic", "attic"}));
    // Where all of them start alike, that says nothing.
    CHECK(sharedStarts({"Sensor 1", "Sensor 2", "Sensor 3"}) == List({"", "", ""}));
    CHECK(sharedStarts({"", " ", "Mood"}) == List({"", "", ""}));
    CHECK(sharedStarts({}).empty());
    return report();
}
