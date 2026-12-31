// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "appmodel.h"
#include "wholeproject.h"

#include <QFile>
#include <QTemporaryDir>

// What the tests of the app share. They go through the app's own steps, without the
// screens.

// A file with this text, which is there until the test ends.
inline QUrl write(const QByteArray &text, const QString &name = QStringLiteral("test.csv"))
{
    static QTemporaryDir files;
    QFile file(files.filePath(name));
    if (file.open(QIODevice::WriteOnly))
        file.write(text);
    return QUrl::fromLocalFile(file.fileName());
}

// Saves a project that is written as text, the way the app does.
inline void saveIn(const QTemporaryDir &folder, const QByteArray &project)
{
    const auto read = readProject(project.toStdString());
    if (!read || !ProjectStore(folder.path()).save(*read).isEmpty())
        qFatal("This project can't be saved");
}

inline int rowNamed(ColumnsModel *columns, const QString &name)
{
    for (int row = 0; row < columns->rowCount(); ++row) {
        if (columns->index(row).data(ColumnsModel::NameRole) == name)
            return row;
    }
    return -1;
}
