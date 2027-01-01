// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "health.h"

#include <QObject>

#include <memory>
#include <string>
#include <vector>

// Saves moods in the health app on the device, and takes out only what this app saved there.
// It is apart from HealthReader, so that reading can never write. Each system has its own file
// for this, and most have no health app.
class HealthWriter : public QObject
{
    Q_OBJECT

public:
    struct Mood
    {
        std::string id; // see basset::HealthLink
        int version = 1;
        basset::HealthRecords::Moment when;
        double value = 0; // from -1 (Very Unpleasant) to 1 (Very Pleasant)
        bool wholeDay = false;
    };

    // Null where there is nothing to save in.
    static std::unique_ptr<HealthWriter> create();

    // Asks the user for permission. Always ends with asked(), later on.
    virtual void ask() = 0;
    // Saves these, each in place of an older version, and takes out the ones with the ids in
    // `gone`. Doing it again changes nothing. Always ends with finished(), later on.
    virtual void change(const std::vector<Mood> &moods, const std::vector<std::string> &gone) = 0;

signals:
    // `allowed` is whether the app may save now. `error` is empty when the user said no.
    void asked(bool allowed, const QString &error);
    // Whether all of it was done. If not, anything between nothing and all of it was.
    void finished(bool done, const QString &error);
};
