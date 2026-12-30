// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "project.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

namespace {
constexpr int FileFormat = 1; // raise it when an older app could misread the file
constexpr qint64 LogLimit = 1024 * 1024;
constexpr auto OwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

std::optional<Project> read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
    const int format = json[QStringLiteral("format")].toInt();
    if (format < 1 || format > FileFormat)
        return std::nullopt;
    Project project;
    project.id = json[QStringLiteral("id")].toString();
    project.name = json[QStringLiteral("name")].toString();
    project.mainSet = json[QStringLiteral("main")].toString();
    project.created = QDateTime::fromString(json[QStringLiteral("created")].toString(), Qt::ISODate);
    if (project.id != QFileInfo(path).completeBaseName())
        return std::nullopt;
    for (const QJsonValue value : json[QStringLiteral("dataSets")].toArray()) {
        const auto set = DataSet::fromJson(value.toObject());
        if (!set)
            return std::nullopt;
        project.dataSets.append(*set);
    }
    return project;
}
}

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

const DataSet *Project::mainMeasure() const
{
    const DataSet *first = nullptr;
    for (const DataSet &set : dataSets) {
        if (!set.reading.canBeCharted())
            continue;
        if (set.id == mainSet)
            return &set;
        if (!first)
            first = &set;
    }
    return first;
}

ProjectStore::ProjectStore(const QString &folder)
    : m_folder(folder)
{
}

QString ProjectStore::pathOf(const QString &id) const
{
    return m_folder.filePath(QStringLiteral("projects/%1.json").arg(id));
}

QList<Project> ProjectStore::loadAll(int *unreadable) const
{
    QList<Project> projects;
    int failed = 0;
    const QDir folder(m_folder.filePath(QStringLiteral("projects")));
    for (const QFileInfo &file : folder.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        if (const auto project = read(file.filePath()))
            projects.append(*project);
        else
            ++failed;
    }
    std::sort(projects.begin(), projects.end(),
              [](const Project &a, const Project &b) { return a.created < b.created; });
    if (unreadable)
        *unreadable = failed;
    return projects;
}

QString ProjectStore::save(const Project &project) const
{
    QJsonArray sets;
    for (const DataSet &set : project.dataSets)
        sets.append(set.toJson());
    const QJsonObject json{{QStringLiteral("format"), FileFormat},
                           {QStringLiteral("id"), project.id},
                           {QStringLiteral("name"), project.name},
                           {QStringLiteral("main"), project.mainSet},
                           {QStringLiteral("created"), project.created.toString(Qt::ISODate)},
                           {QStringLiteral("dataSets"), sets}};
    const QByteArray bytes = QJsonDocument(json).toJson(QJsonDocument::Compact);

    m_folder.mkpath(QStringLiteral("projects"));
    // QSaveFile replaces the old file only once the new one is complete.
    QSaveFile file(pathOf(project.id));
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

QString ProjectStore::logPath() const
{
    return m_folder.filePath(QStringLiteral("import-log.txt"));
}

void ProjectStore::logRejected(const QString &fileName, const QStringList &reasons) const
{
    m_folder.mkpath(QStringLiteral("."));
    const QString path = logPath();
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
