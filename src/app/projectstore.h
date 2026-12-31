// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "library.h"
#include "project.h"

#include <QDir>
#include <QList>
#include <QStringList>

// Projects saved on this device, one file each. They are never sent anywhere.
class ProjectStore
{
public:
    explicit ProjectStore(const QString &folder);

    // A project whose file can't be read is left out and counted.
    // One that an earlier version saved in another way is copied before it is changed.
    QList<basset::Project> loadAll(int *unreadable) const;
    // Returns an error to show, or nothing. The old file stays if saving fails.
    QString save(const basset::Project &project) const;
    QString remove(const QString &id) const;

    // How the projects are arranged. If the file can't be read, `problem` says so.
    basset::Library loadLibrary(QString *problem);
    // Returns an error to show, or nothing. A file that this app can't read is
    // copied first, and nothing is saved if that fails.
    QString saveLibrary(const basset::Library &library);

    // Adds a rejected import to the log: where and why, never the values.
    void logRejected(const QString &fileName, const QStringList &reasons) const;

private:
    void bringUpToDate(basset::Project &project) const;
    QString pathOf(const QString &id) const;
    QString libraryPath() const;
    QDir m_folder;
    bool m_libraryUnread = false; // there is a file, and what is in it is not loaded
};
