// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QtQml/qqmlregistration.h>

// A list that stays short however much is in it, the same on each screen that has one: groups
// that open and close, medications that are archived closed, and many names split by their
// first letter. A search looks through all of it. What is in it is up to each screen.
class LongList : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(int found READ found NOTIFY foundChanged) // how many fit the search

public:
    enum Role {
        KeyRole = Qt::UserRole + 1,
        NameRole, // also of a group
        AboutRole, // a quiet second line, or nothing
        CountRole, // what is at the end of the row, in words
        LevelRole, // how far in it is, from 0
        GroupRole, // what toggle() takes, on a heading. Empty on anything else
        FoldRole, // on a heading that opens and closes: "open" or "closed"
        MoreRole, // the row that shows the rest of a group
        MemoryRole, // from memory, which has a screen of its own
        TickedRole, // or switched on
        CellsRole, // what a table shows after the name
    };

    explicit LongList(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    int found() const { return m_found; }

    // Opens a group that is closed, and the other way round.
    Q_INVOKABLE void toggle(const QString &group);

    // Names in order, in ranges by their first letters with about as many in each.
    struct Range
    {
        QString title; // such as "A to C"
        QStringList names;
    };
    static QList<Range> byLetter(QStringList names);

    void refresh(); // reads everything again
    virtual void startOver(); // for another visit to the screen

signals:
    void changed();
    void searchChanged();
    void foundChanged();
    void readAgain(); // everything, not only for a search

protected:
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
        QStringList cells = {};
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
        size_t most = 5; // to this
    };

    virtual std::vector<Row> makeRows() = 0;
    // What the rows of these are known by.
    virtual QString keyOf(const basset::DataSet &set) const;
    virtual bool isTicked(const QString &) const { return false; }
    // How many these are, in words, for a heading.
    virtual QString counted(const QStringList &keys) const;
    virtual bool countsAreWhole() const { return false; } // and need nothing after them

    bool isSearch() const { return !m_search.simplified().isEmpty(); }
    bool isOpen(const QString &group, bool startsClosed) const;
    // Adds a heading with those below it that are to be seen.
    void add(std::vector<Row> &rows, const Group &group, std::vector<Row> things);
    void addBelow(std::vector<Row> &rows, const Group &group, std::vector<Row> things); // no heading
    // Those that are in use, most used first, and those that are archived.
    void addMedications(std::vector<Row> &rows, std::vector<const basset::DataSet *> sets, int level = 0);
    // The same, in the order that they come. `order` says which that is, for those in use.
    void addMedications(std::vector<Row> &rows, const std::vector<Row> &current, const std::vector<Row> &archived,
                        const QString &order, int level);
    void update(); // the rows, after something else than the data changed

    static bool comesBefore(const QString &a, const QString &b); // as names in a list
    static QString name(const basset::DataSet &set);
    static QString entries(const basset::DataSet &set);
    // The first and last day as `format` says, or one of them if they look the same.
    static QString days(const basset::DataSet &set, const QString &format);

    QHash<QString, QStringList> m_members; // of each group, those that fit the search

private:
    std::vector<Row> read();
    void setRows(std::vector<Row> rows);

    std::vector<Row> m_rows;
    int m_found = 0;
    QString m_search;
    QSet<QString> m_turned; // groups that are not the way they start
};
