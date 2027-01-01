// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <string>
#include <vector>

// Puts the many columns of a file in order for a person.
namespace basset {

// For each name, the words at its start that others share, such as "Living room" for "Living
// room light". Empty for a name that starts like no other one, or if all of them start alike.
std::vector<std::string> sharedStarts(const std::vector<std::string> &names);

}
