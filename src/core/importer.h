// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "csv.h"
#include "dataset.h"

// What a column looks like. The first guess is made from this.
struct ColumnFacts
{
    int filled = 0;
    int numbers = 0;
    int levels = 0; // names of moods, such as "Slightly Pleasant"
    int yesNos = 0;
    bool wholeNumbers = true;
    double lowest = 0;
    double highest = 0;
    int distinct = 0; // stops counting at 21
    QStringList samples; // the first few different values

    // Whether most of the values make sense as this kind.
    bool fits(Kind kind) const;
};

ColumnFacts lookAt(const QStringList &values, const Reading &reading);

// Fixed rules: what the column's name and values suggest it is.
void guess(Reading &reading, const ColumnFacts &facts);

// Something in the file that stops the import.
struct Problem
{
    int line = 0;
    QString title; // what is wrong and where, without any value from the file
    QString fix; // what to do about it
    QString original; // the row as it was written
    bool aboutValue = false; // reading the column as something else may solve it
};

struct FileError
{
    QString title;
    QString fix;
};

// A file that has been read but not saved. The user can correct the guesses.
// It is imported whole or not at all.
class ImportDraft
{
public:
    static constexpr qint64 SizeLimit = 100 * 1024 * 1024;

    // Fills in `error` if the file as a whole can't be used.
    static ImportDraft read(const QByteArray &bytes, const QString &fileName, FileError *error);

    QString fileName;
    QStringList columnNames;
    int dateColumn = -1;
    int timeColumn = -1; // a separate column with the time of day, or -1

    // One for each column of the file, in the same order.
    QList<Reading> readings;
    QList<ColumnFacts> facts;

    bool isDateOrTime(int column) const { return column == dateColumn || column == timeColumn; }
    void setDateColumn(int column);
    // Empty while the user still has to say.
    std::optional<DateOrder> dateOrder() const { return m_dateOrder; }
    void setDateOrder(DateOrder order);
    qsizetype rowCount() const { return m_table.rows.size(); }
    // A date from the file that can be read two ways, if they all can. Empty
    // when there is nothing to ask.
    QString exampleDate() const { return m_exampleDate; }

    // Every problem in the file, in order.
    QList<Problem> check() const;
    // The data sets to save. Only use this when check() finds nothing.
    QList<DataSet> dataSets() const;

private:
    QStringList column(int index) const;
    std::optional<DateOrder> findDateOrder();
    void readDates();

    CsvTable m_table;
    QList<WhenReading> m_dates; // one for each row
    std::optional<DateOrder> m_dateOrder;
    QString m_exampleDate;
};
