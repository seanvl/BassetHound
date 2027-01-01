// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "groups.h"
#include "project.h"

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// The screen where the user puts moods into groups of their own: splitting, joining and
// naming them. Nothing is saved until save(). QML calls it App.groups.
class GroupsModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // Whether the main measure has moods to group, and whether the user did that already.
    Q_PROPERTY(bool fits READ fits NOTIFY refreshed)
    Q_PROPERTY(bool made READ made NOTIFY refreshed)
    // From best to worst: name, canJoin, and levels with name, level, side, days and canSplit.
    Q_PROPERTY(QVariantList groups READ groupList NOTIFY changed)
    // What is wrong with the names, or nothing, and which group it is about, or -1.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int wrong READ wrong NOTIFY errorChanged)

public:
    // `project` gives the open project, or null, and `save` keeps a changed one.
    GroupsModel(std::function<const basset::Project *()> project,
                std::function<bool(const basset::Project &)> save, QObject *parent = nullptr);

    bool fits() const { return m_fits; }
    bool made() const { return m_made; }
    QVariantList groupList() const;
    QString error() const { return m_error; }
    int wrong() const { return m_wrong; }

    // Starts with the saved groups, or with the suggested ones.
    Q_INVOKABLE void start();
    Q_INVOKABLE void startOver();
    Q_INVOKABLE void rename(int group, const QString &name);
    // Splits it right below a level.
    Q_INVOKABLE void split(int group, int level);
    Q_INVOKABLE void join(int group); // with the one below it
    // Saves the groups and shows the chart in them. False if a name has to change first.
    Q_INVOKABLE bool save();

    // Starts with a mood that is not saved yet. check() says whether the names are fine, and chosen() has
    // the groups for saving them along with it.
    void startWith(const basset::DataSet &set);
    bool check();
    const std::vector<basset::MoodGroup> &chosen() const { return m_groups; }

    void refresh(); // reads the project again

signals:
    void refreshed();
    void changed();
    void errorChanged();

private:
    void setError(const QString &error, int group);

    std::function<const basset::Project *()> m_project;
    std::function<bool(const basset::Project &)> m_save;
    bool m_fits = false;
    bool m_made = false;
    std::vector<basset::MoodGroup> m_groups;
    std::array<int, 7> m_days{};
    QString m_error;
    int m_wrong = -1;
};
