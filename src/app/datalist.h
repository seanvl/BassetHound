// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "columnsmodel.h"
#include "longlist.h"

#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// Everything that the open project holds, one row each. One of them is picked, and the screen
// shows its settings.
// It never changes a project itself. QML calls it App.dataList.
class DataList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed) // without those from memory
    // The one that the user picked. Until then, it is what the chart opens on.
    Q_PROPERTY(QString picked READ picked WRITE pick NOTIFY pickedChanged)
    Q_PROPERTY(bool hasPicked READ hasPicked NOTIFY pickedChanged) // whether the user did
    // What the screen needs to know about it, besides its column in App.tidy.columns: row,
    // about, layer, isMain, canBeMain, canShow, on, archived and isHealth.
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)
    // The same as the roles of its column.
    Q_PROPERTY(QVariantMap column READ column NOTIFY detailsChanged)
    // Whether the user ticks several, to change them together.
    Q_PROPERTY(bool selecting READ isSelecting WRITE setSelecting NOTIFY changed)
    // What is ticked: count, names, medications with more than one dose, measures, and combines,
    // the ways to combine a day that all of those measures have.
    Q_PROPERTY(QVariantMap ticked READ tickedFacts NOTIFY tickedChanged)
    // Groups to tick as a whole: group, name and all, whether they are all ticked.
    Q_PROPERTY(QVariantList wholes READ wholes NOTIFY tickedChanged)

public:
    // `project` gives the open project, or null. The columns have to outlive this.
    DataList(std::function<const basset::Project *()> project, const ColumnsModel &columns,
             std::function<QVariantList()> memories, QObject *parent = nullptr);

    int total() const;
    QString picked() const;
    void pick(const QString &key); // an empty one is what the chart opens on
    bool hasPicked() const;
    QVariantMap details() const;
    QVariantMap column() const;

    bool isSelecting() const { return m_isSelecting; }
    void setSelecting(bool selecting); // either way, nothing is ticked afterwards
    QStringList ticked() const; // those that are still there, in the project's order
    QVariantMap tickedFacts() const;
    QVariantList wholes() const;
    Q_INVOKABLE void tick(const QString &key); // or takes the tick away
    // Ticks all in a group that fit the search, or none if they all were.
    Q_INVOKABLE void tickAll(const QString &group);

    void startOver() override;

signals:
    void pickedChanged();
    void detailsChanged();
    void tickedChanged();

protected:
    std::vector<Row> makeRows() override;
    bool isTicked(const QString &key) const override { return m_ticked.contains(key); }
    QString counted(const QStringList &keys) const override; // while selecting, with how many are ticked
    bool countsAreWhole() const override { return m_isSelecting; }

private:
    std::function<const basset::Project *()> m_project;
    const ColumnsModel &m_columns;
    std::function<QVariantList()> m_memories;
    QString m_picked;
    bool m_isSelecting = false;
    QSet<QString> m_ticked;
};
