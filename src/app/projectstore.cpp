// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "projectstore.h"

#include "convert.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QSaveFile>

#include <algorithm>

namespace {
constexpr qint64 LogLimit = 1024 * 1024;
constexpr auto OwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
}

ProjectStore::ProjectStore(const QString &folder)
    : m_folder(folder)
{
}

QString ProjectStore::pathOf(const QString &id) const
{
    return m_folder.filePath(QStringLiteral("projects/%1.json").arg(id));
}

QList<basset::Project> ProjectStore::loadAll(int *unreadable) const
{
    QList<basset::Project> projects;
    *unreadable = 0;
    const QDir folder(m_folder.filePath(QStringLiteral("projects")));
    for (const QFileInfo &info : folder.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        QFile file(info.filePath());
        const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        auto project = basset::Project::read({bytes.constData(), size_t(bytes.size())});
        if (project && toQt(project->id) == info.completeBaseName())
            projects.append(std::move(*project));
        else
            ++*unreadable;
    }
    std::sort(projects.begin(), projects.end(), [](const basset::Project &a, const basset::Project &b) {
        return a.created < b.created;
    });
    return projects;
}

QString ProjectStore::save(const basset::Project &project) const
{
    const QByteArray bytes = QByteArray::fromStdString(project.write());
    m_folder.mkpath(QStringLiteral("projects"));
    // QSaveFile replaces the old file only once the new one is complete.
    QSaveFile file(pathOf(toQt(project.id)));
    if (file.open(QIODevice::WriteOnly) && file.setPermissions(OwnerOnly)
        && file.write(bytes) == bytes.size() && file.commit())
        return {};
    return QCoreApplication::translate("Project",
        "The project could not be saved (%1). Check that this device has free space, then try "
        "again. What was saved before is unchanged.").arg(file.errorString());
}

QString ProjectStore::remove(const QString &id) const
{
    QFile file(pathOf(id));
    if (!file.exists() || file.remove())
        return {};
    return QCoreApplication::translate("Project",
        "The project could not be deleted (%1). Nothing was changed.").arg(file.errorString());
}

void ProjectStore::logRejected(const QString &fileName, const QStringList &reasons) const
{
    m_folder.mkpath(QStringLiteral("."));
    const QString path = m_folder.filePath(QStringLiteral("import-log.txt"));
    if (QFileInfo(path).size() > LogLimit) {
        QFile::remove(path + QStringLiteral(".old"));
        QFile::rename(path, path + QStringLiteral(".old"));
    }
    QFile file(path);
    if (!file.open(QIODevice::Append | QIODevice::Text))
        return;
    file.setPermissions(OwnerOnly);
    QString entry = QStringLiteral("%1  %2  not imported, problems: %3\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODate), fileName).arg(reasons.size());
    for (const QString &reason : reasons)
        entry += QStringLiteral("    ") + reason + u'\n';
    file.write(entry.toUtf8());
}
