// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "importer.h"

#include <QByteArray>
#include <QString>

// What importing needs from the device, which the engine leaves to the app.

// An id for a new project or data set.
std::string newId();

// Reads a file, with its times in the zone of this device. Fills in `error` if the
// file as a whole can't be used.
basset::ImportDraft readDraft(const QByteArray &bytes, basset::FileError &error);

// The data sets of a draft, with an id and the file's name.
std::vector<basset::DataSet> newDataSets(const basset::ImportDraft &draft, const QString &fileName);
