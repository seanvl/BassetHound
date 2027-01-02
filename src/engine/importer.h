// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"
#include "csv.h"
#include "project.h"

#include <map>

namespace basset {

// Whether the same value twice at one time is only one value for a data set of this kind.
// Two events with the same name at the same time are two events.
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
    bool aboutValue = false; // reading a column another way may solve it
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
    // One value as it was written.
    std::string_view cell(std::size_t row, std::size_t column) const { return m_table.rows[row].cell(column); }

    // The columns that could say when each record happened, in the file's order.
    const std::vector<std::size_t> &dateColumns() const { return m_dateColumns; }
    // The one in use. It is only a guess until dateColumnIsKnown().
    std::size_t dateColumn() const { return m_dateColumn; }
    // False while the file has several date columns and the user hasn't chosen.
    bool dateColumnIsKnown() const { return m_dateColumnIsKnown; }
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
    // For a mood column of a health app: see DataSet::aboutDay.
    std::map<std::size_t, std::vector<When>> aboutDay;
    // For a medication of a health app: when it was due, and whether it is archived there.
    std::map<std::size_t, DosePlan> plans;
    bool plansKnown = true; // false if only the archiving is known this time

    // Every problem in the file, in order.
    std::vector<Problem> check() const;
    // What a column holds, in order of time. A repeated value is left out, except for
    // events and for amounts that add up.
    std::vector<Record> records(std::size_t column, const Reading &reading) const;
    bool keepsRepeats(const Reading &reading) const;
    // The same, with or without the same value twice at the same time.
    std::vector<Record> records(std::size_t column, bool withRepeats) const;
    // Whether the same amount twice at one time is two amounts, such as two coffees of 5,
    // or one that was written twice. Nothing until the user says, and then both count, so
    // that nothing is lost.
    std::optional<bool> repeatsCount = {};
    // At how many times there is more than one value.
    int timesWithSeveral(std::size_t column) const;
    // The first value that is there twice at the same time.
    std::optional<Record> firstRepeat(std::size_t column) const;
    // The data sets to save, without ids or a source. Only use this when check()
    // finds nothing.
    std::vector<DataSet> dataSets() const;

private:
    void nameColumns();
    // Fills in m_dateColumns and returns the likeliest one, or None.
    std::size_t findDateColumns();
    void readDatesFrom(std::size_t column);
    std::optional<DateOrder> findDateOrder();
    void readDates();

    CsvTable m_table;
    std::vector<std::string> m_names; // like the table's, but all different
    std::vector<std::size_t> m_dateColumns;
    std::size_t m_dateColumn = None;
    bool m_dateColumnIsKnown = false;
    std::size_t m_timeColumn = None;
    std::vector<WhenReading> m_dates; // one for each row
    std::optional<DateOrder> m_dateOrder;
    std::string m_exampleDate;
    ZoneOffset m_zone;
};

}
