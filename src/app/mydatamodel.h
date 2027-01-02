// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "projectstore.h"

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>

// What the screens say about My data: everything that is in it, and what the open project
// can choose from. It changes nothing itself. QML calls it App.myData.
class MyDataModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // Each has key, name, about, used and onlyIn. `about` is where it came from, how much
    // there is and from when. `onlyIn` is the name of the one project that may use it, or empty.
    // For a list of them there are also kind, charted, archived, records, from, when and last, the
    // number of its last day.
    // Those of the open project also have `others`, the other projects that use it.
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    // What the open project does not use yet.
    Q_PROPERTY(QVariantList offered READ offered NOTIFY changed)
    // Projects that can come back: id, name and when.
    Q_PROPERTY(QVariantList deletedProjects READ deletedProjects NOTIFY changed)

public:
    // The store has to outlive this. `project` gives the open project, or null.
    MyDataModel(const ProjectStore &store, std::function<const basset::Project *()> project, QObject *parent = nullptr);

    QVariantList items() const;
    QVariantList offered() const;
    QVariantList deletedProjects() const;
    // The projects that use it, in words, such as "My mood, and Naps (deleted)". Empty if none do.
    static QString usedIn(const ProjectStore::Held &held, const QString &except = {});

    void refresh();

signals:
    void changed();

private:
    QVariantMap described(const ProjectStore::Held &held) const;

    const ProjectStore &m_store;
    std::function<const basset::Project *()> m_project;
    // Looking it up takes a while, and several places on a screen ask for it.
    mutable std::optional<QVariantList> m_items;
};
