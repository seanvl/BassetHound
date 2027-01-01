// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "healthreader.h"
#include "healthwriter.h"

// Reads made-up health records from a JSON file, to try the screens for Apple Health on a
// computer that doesn't have it. The start option --health uses it.
std::unique_ptr<HealthReader> healthFromFile(const QString &path);
// Saves moods in that file, as the health app would.
std::unique_ptr<HealthWriter> healthToFile(const QString &path);
