// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "health.h"

#include <QObject>

#include <memory>

// Reads records from the health app on the device. It only reads: see
// HealthWriter for the moods that this app saves there. Each system has its own file for this, and most have no health app.
class HealthReader : public QObject
{
    Q_OBJECT

public:
    struct Kinds
    {
        bool mood = true;
        bool sleep = true;
        bool steps = true;
        bool medications = true;
    };

    // Null where there is nothing to read from.
    static std::unique_ptr<HealthReader> create();

    // Asks the user for permission, for these kinds only, and reads them. Always ends
    // with finished(), later on.
    virtual void start(Kinds kinds) = 0;

signals:
    // `error` says why nothing could be read. It is empty when the user said no, because
    // the device does not tell.
    void finished(const basset::HealthRecords &records, const QString &error);
};
