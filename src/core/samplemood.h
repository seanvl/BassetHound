// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dailyseries.h"

// Made-up mood records for trying out the chart. Nobody's real data.
// The values are the same every time; only the dates move with `lastDay`.
DailySeries sampleMood(QDate lastDay, int days);
