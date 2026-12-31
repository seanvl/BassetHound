// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "projectstore.h"

#include "convert.h"
#include "health.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QSaveFile>

#include <algorithm>

namespace {
constexpr qint64 LogLimit = 1024 * 1024;
// A project as it was before this version changed how its moods are kept.
const QString CopyName = QStringLiteral("copies/%1-before-one-mood.json");
constexpr auto OwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

// Returns what went wrong, or nothing. The old file stays until the new one is
// complete.
QString writeFile(const QString &path, const std::string &text)
{
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.setPermissions(OwnerOnly)
        && file.write(text.data(), qint64(text.size())) == qint64(text.size()) && file.commit())
        return {};
    return file.errorString();
}

std::optional<basset::Library> readLibrary(const QString &path)
{
    QFile file(path);
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    return basset::Library::read({bytes.constData(), size_t(bytes.size())});
}

QString saveProblem(const QString &error)
{
    return QCoreApplication::translate("Project",
        "This could not be saved (%1). Check that this device has free space, then try again.")
        .arg(error);
}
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
        if (project && toQt(project->id) == info.completeBaseName()) {
            bringUpToDate(*project);
            projects.append(std::move(*project));
        } else {
            ++*unreadable;
        }
    }
    std::sort(projects.begin(), projects.end(), [](const basset::Project &a, const basset::Project &b) {
        return a.created < b.created;
    });
    return projects;
}

void ProjectStore::bringUpToDate(basset::Project &project) const
{
    basset::Project changed = project;
    if (!basset::joinHealthMoods(changed))
        return;
    // Without a copy, or if it can't be saved, everything stays as it was.
    const QString id = toQt(project.id);
    const QString copy = m_folder.filePath(CopyName.arg(id));
    m_folder.mkpath(QStringLiteral("copies"));
    if (!QFile::exists(copy) && !QFile::copy(pathOf(id), copy))
        return;
    if (basset::Project::read(changed.write()) && save(changed).isEmpty())
        project = std::move(changed);
}

QString ProjectStore::save(const basset::Project &project) const
{
    m_folder.mkpath(QStringLiteral("projects"));
    const QString error = writeFile(pathOf(toQt(project.id)), project.write());
    if (error.isEmpty())
        return {};
    return QCoreApplication::translate("Project",
        "The project could not be saved (%1). Check that this device has free space, then try "
        "again. What was saved before is unchanged.").arg(error);
}

QString ProjectStore::libraryPath() const
{
    return m_folder.filePath(QStringLiteral("library.json"));
}

basset::Library ProjectStore::loadLibrary(QString *problem)
{
    if (!QFile::exists(libraryPath()))
        return {};
    if (auto library = readLibrary(libraryPath()))
        return *library;
    m_libraryUnread = true;
    *problem = QCoreApplication::translate("Project",
        "Your folders and favorites could not be read, so the projects are listed without them. "
        "Every project is still here. A newer version of the app may have saved them. The file is "
        "library.json in %1, and the app copies it before saving a new one.")
        .arg(QDir::toNativeSeparators(m_folder.path()));
    return {};
}

QString ProjectStore::saveLibrary(const basset::Library &library)
{
    m_folder.mkpath(QStringLiteral("."));
    const QString path = libraryPath();
    if (QFile::exists(path) && (m_libraryUnread || !readLibrary(path))) {
        QFile old(path);
        const QString copy = m_folder.filePath(QStringLiteral("library-%1.json")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
        if (!old.copy(copy))
            return saveProblem(old.errorString());
        m_libraryUnread = false;
    }
    const QString error = writeFile(path, library.write());
    return error.isEmpty() ? QString() : saveProblem(error);
}

QString ProjectStore::remove(const QString &id) const
{
    QFile file(pathOf(id));
    QFile copy(m_folder.filePath(CopyName.arg(id)));
    if ((!file.exists() || file.remove()) && (!copy.exists() || copy.remove()))
        return {};
    return QCoreApplication::translate("Project",
        "The project could not be deleted (%1). Nothing was changed.").arg(file.exists() ? file.errorString() : copy.errorString());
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
