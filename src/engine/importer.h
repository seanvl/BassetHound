// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"
#include "csv.h"
#include "project.h"

namespace basset {

// Whether a data set of this kind has at most one value at a time. Two events with
// the same name at the same time are two events.
inline bool holdsOneValue(Kind kind)
{
    return kind == Kind::Mood || kind == Kind::Number || kind == Kind::YesNo;
}

// Something wrong with the file as a whole.
struct FileError
{
    std::string title;
    std::string fix; // what to do about it
};

// A row that stops the import.
struct Problem
{
    int line = 0;
    std::string title; // what is wrong and where, without any value from the file
    std::string fix;
    std::string original; // the row as it was written
    bool aboutValue = false; // reading the column as something else may solve it
};

// A file that has been read but not saved. The user can correct the guesses.
// It is imported whole or not at all.
class ImportDraft
{
public:
    static constexpr std::size_t None = static_cast<std::size_t>(-1);

    // Fills in `error` if the file as a whole can't be used.
    static ImportDraft read(std::string_view bytes, FileError &error, ZoneOffset zone = {});

    const std::vector<std::string> &columnNames() const { return m_names; }
    std::size_t rowCount() const { return m_table.rows.size(); }

    std::size_t dateColumn() const { return m_dateColumn; }
    // A separate column with the time of day, or None.
    std::size_t timeColumn() const { return m_timeColumn; }
    void setDateColumn(std::size_t column);
    bool isDateOrTime(std::size_t column) const
    {
        return column == m_dateColumn || column == m_timeColumn;
    }

    // Empty while the user still has to say.
    std::optional<DateOrder> dateOrder() const { return m_dateOrder; }
    void setDateOrder(DateOrder order);
    // A date from the file that can be read two ways, if they all can. Empty
    // when there is nothing to ask.
    const std::string &exampleDate() const { return m_exampleDate; }

    // One for each column of the file, in the same order.
    std::vector<Reading> readings;
    std::vector<ColumnFacts> facts;

    // Every problem in the file, in order.
    std::vector<Problem> check() const;
    // What a column holds, in order of time. A kind that holds one value for each
    // time leaves out repeats.
    std::vector<Record> records(std::size_t column, Kind kind) const;
    // The data sets to save, without ids or a source. Only use this when check()
    // finds nothing.
    std::vector<DataSet> dataSets() const;

private:
    void nameColumns();
    std::size_t findDateColumn() const;
    std::optional<DateOrder> findDateOrder();
    void readDates();

    CsvTable m_table;
    std::vector<std::string> m_names; // like the table's, but all different
    std::size_t m_dateColumn = None;
    std::size_t m_timeColumn = None;
    std::vector<WhenReading> m_dates; // one for each row
    std::optional<DateOrder> m_dateOrder;
    std::string m_exampleDate;
    ZoneOffset m_zone;
};

}
