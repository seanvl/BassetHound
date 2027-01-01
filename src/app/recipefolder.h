// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QDir>
#include <QList>

// The folder with recipes that the user can reach, on an iPhone with the Files app. It has the
// built-in ones, for looking at and copying, with a guide, and those of the user. The app never
// deletes anything in the second part, and changes a file there only when the user saves it.
class RecipeFolder
{
public:
    explicit RecipeFolder(const QString &path) : m_folder(path) {}

    struct File
    {
        QString key; // its place in the folder
        bool isBuiltIn = false;
        QByteArray text; // only the beginning if it is too long for a recipe
    };

    QString path() const { return m_folder.path(); }
    // Makes the folder if it isn't there, and puts the recipes of this app in it. A built-in one
    // that the user changed moves to the user's own. Returns an error to show, or nothing.
    QString prepare();
    // The built-in ones first.
    QList<File> files() const;
    // Saves a recipe as a new file of the user. Returns an error to show, or nothing.
    QString add(const QString &name, const QByteArray &text);
    // Puts a new text in a file of the user, unless the file is no longer what it was `before`.
    QString change(const QString &key, const QByteArray &before, const QByteArray &text);
    // The name for its file, without what a file can't be called. Empty if nothing is left.
    static QString fileName(const QString &name);

    // How to make a recipe, with every setting. People read it in the app and in the folder.
    static QString guide();

private:
    bool putBuiltIn(const QString &name, const QByteArray &ours);
    QString freeName(const QString &name, const QString &ending) const; // that no file has yet, as a path

    QDir m_folder;
};
