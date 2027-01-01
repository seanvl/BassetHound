// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipefolder.h"

#include "recipefile.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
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

QByteArray builtInRecipe()
{
    return contents(QStringLiteral(":/recipes/apple-health.json"));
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
    const bool isDone = putBuiltIn(QStringLiteral("apple-health.json"), builtInRecipe())
        && putBuiltIn(QStringLiteral("How to make your own recipe.txt"), guide().toUtf8());
    return isDone ? QString() : problem;
}

bool RecipeFolder::putBuiltIn(const QString &name, const QByteArray &ours)
{
    const QString path = m_folder.filePath(BuiltIn + u'/' + name);
    const QByteArray there = contents(path);
    if (there == ours)
        return true;
    const QByteArray marks = contents(m_folder.filePath(Written)); // one line for each text
    const QFileInfo file(name);
    if (QFile::exists(path) && !marks.split('\n').contains(markOf(there))
        && !QFile::rename(path, freeName(file.completeBaseName() + QStringLiteral(", changed"), file.suffix())))
        return false;
    // The mark comes first. Without the file, it does no harm.
    return (marks.split('\n').contains(markOf(ours)) || write(m_folder.filePath(Written), marks + '\n' + markOf(ours)))
        && write(path, ours);
}

QString RecipeFolder::guide()
{
    return QString::fromUtf8(contents(QStringLiteral(":/recipes/guide.txt")))
        + QString::fromStdString(basset::settingsInWords(builtInRecipe().toStdString()));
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
    if (!m_folder.mkpath(Mine) || !write(freeName(fileName(name), QStringLiteral("json")), text))
        return tr("The recipe could not be saved in %1.").arg(QDir::toNativeSeparators(path()));
    return {};
}

QString RecipeFolder::change(const QString &key, const QByteArray &before, const QByteArray &text)
{
    const QString path = m_folder.filePath(key);
    if (!key.startsWith(Mine + u'/') || contents(path) != before)
        return tr("The file changed in the meantime, so nothing was saved. Go back and open it again.");
    return write(path, text) ? QString() : tr("The recipe could not be saved in %1.").arg(QDir::toNativeSeparators(path));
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

QString RecipeFolder::freeName(const QString &name, const QString &ending) const
{
    const QString start = m_folder.filePath(Mine + u'/' + name);
    QString path = start + u'.' + ending;
    for (int i = 2; QFile::exists(path); ++i)
        path = start + u' ' + QString::number(i) + u'.' + ending;
    return path;
}
