// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "longlist.h"

#include <QVariant>

#include <functional>

class LogModel;

// The entries of one data set, newest first, below the months that they are from. The months
// are below years when there is more than a year of them, and the years below decades when
// there are more than ten. The newest are open. QML calls it App.entryList.
class EntryList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(QString about READ about NOTIFY changed) // how many there are, and from where
    // How many entries are next to each other. In each month they go down first.
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY changed)
    // For going to a month: year, count, and the count of each of its months, oldest first and
    // with the years that have none.
    Q_PROPERTY(QVariantList years READ years NOTIFY changed)
    Q_PROPERTY(bool hasDecades READ hasDecades NOTIFY changed)

public:
    // What an entry has in its cells. In a row with two of them, those of the second follow.
    enum Cell { Place, DayText, Time, Value, From, Level, CellCount };
    Q_ENUM(Cell)

    explicit EntryList(const LogModel &log, QObject *parent = nullptr);

    int total() const { return m_total; }
    QString about() const;
    int columns() const { return m_columns; }
    void setColumns(int columns);
    QVariantList years() const;
    bool hasDecades() const { return m_hasDecades; }

    // Opens that month, and returns its row, or -1 if it has no entries.
    Q_INVOKABLE int goTo(int year, int month);
    void startOver() override;

protected:
    std::vector<Row> makeRows() override;

private:
    struct Month
    {
        int year = 0;
        int month = 0;
        int first = 0; // the places of its entries, from the oldest
        int last = 0;
        int count() const { return last - first + 1; }
    };
    std::vector<Month> readMonths() const; // newest first
    void arrange(const std::vector<Month> &months);
    bool isShown(const QString &group) const { return isOpen(group, !m_startOpen.contains(group)); }
    Row heading(const QString &id, const QString &name, int count, int level, bool isWhole) const;
    void addEntries(std::vector<Row> &rows, const Month &month, int level) const;

    const LogModel &m_log;
    QSet<QString> m_startOpen; // what was so at the start of this visit
    int m_total = 0;
    int m_columns = 1;
    bool m_hasYears = false;
    bool m_hasDecades = false;
};
