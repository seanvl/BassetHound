// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Makes a folder for the app's --data out of projects written as text, such as those in
// tests/projects or from tools/make_projects.py:
//
//     make_data tests/projects /tmp/basset

#include "projectstore.h"
#include "wholeproject.h"

#include <QDirIterator>
#include <QFile>

static QByteArray bytesOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        qCritical("make_data <folder with projects> <new folder>");
        return 1;
    }
    const QDir from(QFile::decodeName(argv[1]));
    ProjectStore store(QFile::decodeName(argv[2]));
    QDirIterator files(from.filePath(QStringLiteral("projects")), {QStringLiteral("*.json")});
    while (files.hasNext()) {
        const auto project = readProject(bytesOf(files.next()).toStdString());
        const QString error = project ? store.save(*project) : QStringLiteral("it can't be read");
        if (!error.isEmpty()) {
            qCritical("%s: %s", qPrintable(files.fileName()), qPrintable(error));
            return 1;
        }
    }
    const auto library = basset::Library::read(bytesOf(from.filePath(QStringLiteral("library.json"))).toStdString());
    return library && !store.saveLibrary(*library).isEmpty() ? 1 : 0;
}
