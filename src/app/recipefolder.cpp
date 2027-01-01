// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipefolder.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QSaveFile>

namespace {
constexpr qint64 Longest = 256 * 1024 + 1; // one more than a recipe may have

// People see these names in the Files app, next to each other.
const QString BuiltIn = QStringLiteral("Built-in");
const QString Mine = QStringLiteral("My recipes");
// What the app wrote last. Anything else in the built-in part was changed by the user.
const QString Written = QStringLiteral("Built-in/.written");

QString tr(const char *text)
{
    return QCoreApplication::translate("RecipeFolder", text);
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(Longest) : QByteArray();
}

bool write(const QString &path, const QByteArray &text)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() && file.commit();
}

QByteArray markOf(const QByteArray &text)
{
    return QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex();
}
}

QString RecipeFolder::prepare()
{
    const QString problem = tr("The Recipes folder can't be written: %1").arg(QDir::toNativeSeparators(path()));
    if (!m_folder.mkpath(BuiltIn) || !m_folder.mkpath(Mine))
        return problem;
    const QByteArray ours = contents(QStringLiteral(":/recipes/apple-health.json"));
    const QString path = m_folder.filePath(BuiltIn + QStringLiteral("/apple-health.json"));
    const QByteArray there = contents(path);
    if (there == ours)
        return {};
    const bool isChanged = QFile::exists(path) && markOf(there) != contents(m_folder.filePath(Written));
    if (isChanged && !QFile::rename(path, freeName(QStringLiteral("apple-health, changed"))))
        return problem;
    // The mark comes first. Without the file, it does no harm.
    return write(m_folder.filePath(Written), markOf(ours)) && write(path, ours) ? QString() : problem;
}

QList<RecipeFolder::File> RecipeFolder::files() const
{
    QList<File> files;
    for (const QString &part : {BuiltIn, Mine}) {
        const QDir folder(m_folder.filePath(part));
        const QStringList names = folder.entryList({QStringLiteral("*.json")}, QDir::Files,
                                                   QDir::Name | QDir::IgnoreCase);
        for (const QString &name : names)
            files.append({part + u'/' + name, part == BuiltIn, contents(folder.filePath(name))});
    }
    return files;
}

QString RecipeFolder::add(const QString &name, const QByteArray &text)
{
    if (!m_folder.mkpath(Mine) || !write(freeName(fileName(name)), text))
        return tr("The recipe could not be saved in %1.").arg(QDir::toNativeSeparators(path()));
    return {};
}

QString RecipeFolder::fileName(const QString &name)
{
    QString file;
    for (const QChar letter : name.simplified()) {
        const bool isBad = QStringLiteral("/\\:*?\"<>|").contains(letter) || letter.category() == QChar::Other_Control;
        file += isBad ? QChar(u' ') : letter;
    }
    file = file.simplified();
    while (file.startsWith(u'.') || file.startsWith(u' ')) // a dot would hide it
        file.remove(0, 1);
    return file;
}

QString RecipeFolder::freeName(const QString &name) const
{
    const QString start = m_folder.filePath(Mine + u'/' + name);
    QString path = start + QStringLiteral(".json");
    for (int i = 2; QFile::exists(path); ++i)
        path = QStringLiteral("%1 %2.json").arg(start).arg(i);
    return path;
}
