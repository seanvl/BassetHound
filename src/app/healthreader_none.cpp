// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// For systems without a health app that Basset Hound can read.

#include "healthreader.h"
#include "healthwriter.h"

std::unique_ptr<HealthReader> HealthReader::create()
{
    return nullptr;
}

std::unique_ptr<HealthWriter> HealthWriter::create()
{
    return nullptr;
}
