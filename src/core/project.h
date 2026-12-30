// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dataset.h"

#include <QDateTime>
#include <QDir>

// A project holds related data sets and opens on its main measure.
struct Project
{
    QString id;
    QString name;
    QString mainSet; // the id of the data set that the chart opens on
    QDateTime created;
    QList<DataSet> dataSets;

    const DataSet *mainMeasure() const;
};

// Projects saved on this device, one file each. Nothing is sent anywhere.
class ProjectStore
{
public:
    explicit ProjectStore(const QString &folder);

    // A project whose file can't be read is left out and counted.
    QList<Project> loadAll(int *unreadable = nullptr) const;
    // Returns an error to show, or nothing. The old file stays if saving fails.
    QString save(const Project &project) const;
    QString remove(const QString &id) const;

    // Adds a rejected import to the log: where and why, never the values.
    void logRejected(const QString &fileName, const QStringList &reasons) const;
    QString logPath() const;

private:
    QString pathOf(const QString &id) const;
    QDir m_folder;
};

QString newId();
