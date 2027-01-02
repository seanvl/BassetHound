// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "columnsmodel.h"
#include "project.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// Everything that the open project holds, one row each, in groups that open and close. A long
// list stays short: medications that are archived are closed, and many names are split by
// their first letter. One of them is picked, and the screen shows its settings.
// It never changes a project itself. QML calls it App.dataList.
class DataList : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed) // without those from memory
    Q_PROPERTY(int found READ found NOTIFY foundChanged) // how many fit the search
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
    enum Role {
        KeyRole = Qt::UserRole + 1,
        NameRole, // also of a group
        AboutRole, // a quiet second line, or nothing
        CountRole, // what is at the end of the row, in words
        LevelRole, // how far in it is, from 0
        GroupRole, // what open() takes, on a heading. Empty on anything else
        FoldRole, // on a heading that opens and closes: "open" or "closed"
        MoreRole, // the row that shows the rest of a group
        MemoryRole, // from memory, which has a screen of its own
        TickedRole,
    };

    // `project` gives the open project, or null. The columns have to outlive this.
    DataList(std::function<const basset::Project *()> project, const ColumnsModel &columns,
             std::function<QVariantList()> memories, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    int total() const;
    int found() const { return m_found; }
    QString picked() const;
    void pick(const QString &key); // an empty one is what the chart opens on
    bool hasPicked() const;
    QVariantMap details() const;
    QVariantMap column() const;

    // Opens a group that is closed, and the other way round.
    Q_INVOKABLE void toggle(const QString &group);

    bool isSelecting() const { return m_isSelecting; }
    void setSelecting(bool selecting); // either way, nothing is ticked afterwards
    QStringList ticked() const; // those that are still there, in the project's order
    QVariantMap tickedFacts() const;
    QVariantList wholes() const;
    Q_INVOKABLE void tick(const QString &key); // or takes the tick away
    // Ticks all in a group that fit the search, or none if they all were.
    Q_INVOKABLE void tickAll(const QString &group);

    // Names in order, in ranges by their first letters with about as many in each.
    struct Range
    {
        QString title; // such as "A to C"
        QStringList names;
    };
    static QList<Range> byLetter(QStringList names);

    void refresh(); // reads the project again
    void startOver(); // for another visit to the screen

signals:
    void changed();
    void foundChanged();
    void pickedChanged();
    void detailsChanged();
    void tickedChanged();

private:
    struct Row
    {
        QString key;
        QString name;
        QString about = {};
        QString count = {};
        int level = 0;
        QString group = {};
        QString fold = {};
        bool isMore = false;
        bool isMemory = false;
        bool isTicked = false;
        bool operator==(const Row &other) const;
    };
    struct Group
    {
        QString id;
        QString name;
        QString count = {}; // after how many there are
        int level = 0;
        bool startsClosed = false;
        bool byLetter = false; // and otherwise cut short, when there are many
    };

    std::vector<Row> makeRows();
    // Adds a heading with those below it that are to be seen.
    void add(std::vector<Row> &rows, const Group &group, std::vector<Row> things);
    QString counted(const QStringList &keys) const; // in words, for a heading
    bool isOpen(const QString &group, bool startsClosed) const;
    void setRows(std::vector<Row> rows);

    std::function<const basset::Project *()> m_project;
    const ColumnsModel &m_columns;
    std::function<QVariantList()> m_memories;
    std::vector<Row> m_rows;
    int m_found = 0;
    QString m_search;
    QString m_picked;
    bool m_isSelecting = false;
    QSet<QString> m_ticked;
    QHash<QString, QStringList> m_members; // of each group, those that fit the search
    QSet<QString> m_turned; // groups that are not the way they start
};
