// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"
#include "recipefolder.h"

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>

// The recipes that the open project can read its Apple Health data by: what is in the folder,
// what is wrong with a file, and what would change. Nothing changes until the user says so.
// QML calls it App.recipes.
class RecipesModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // The one in use: name and about, and hasFile if it is in the folder just like that.
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    // Those in the folder: key, name, about, file, isBuiltIn, isUsed, state, and mistakes, which
    // is a list of lines.
    Q_PROPERTY(QVariantList files READ files NOTIFY changed)
    // The one that the user is looking at: key, name, changes, days, later and hint. `later` has
    // the rules that differ and do nothing in a project yet. The key is empty without one.
    Q_PROPERTY(QVariantMap chosen READ chosen NOTIFY changed)
    Q_PROPERTY(QString folder READ folder CONSTANT)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)

public:
    struct Source
    {
        std::function<const basset::Project *()> project; // the open one, or null
        std::function<bool(const basset::Project &)> save;
        // Works out what it shows by its own recipe.
        std::function<void(basset::Project &)> workOut;
    };
    RecipesModel(const QString &folder, Source source, QObject *parent = nullptr);

    QVariantMap current() const;
    QVariantList files() const;
    QVariantMap chosen() const;
    QString folder() const;
    QString problem() const { return m_problem; }
    QString message() const { return m_message; }
    bool canUndo() const { return m_before.has_value(); }
    // Whether the project was changed since open().
    bool hasChanged() const { return m_hasChanged; }

    // Whether the open project has any data that a recipe is for.
    Q_INVOKABLE bool isFor(const QString &source) const;
    void open(); // starts anew, for a visit to the screen
    Q_INVOKABLE void look(); // in the folder again
    Q_INVOKABLE void choose(const QString &key); // empty to go back to the list
    Q_INVOKABLE void use(); // the one that was chosen, just as it was shown
    Q_INVOKABLE void undo();
    // Saves a file of the folder under a new name, or the one in use if `key` is empty. Returns
    // what is wrong, or nothing.
    Q_INVOKABLE QString copy(const QString &key, const QString &name);
    Q_INVOKABLE void openFolder() const;

signals:
    void changed();

private:
    const RecipeFolder::File *find(const QString &key) const;
    const basset::Json &used() const; // also when that is the built-in one
    bool save(const basset::Project &project);

    RecipeFolder m_folder;
    Source m_source;
    QList<RecipeFolder::File> m_files;
    RecipeFolder::File m_chosen;
    std::optional<basset::Project> m_before; // what undo() brings back
    QString m_problem;
    QString m_message;
    bool m_hasChanged = false;
};
