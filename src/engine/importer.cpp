// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "importer.h"

#include "medication.h"
#include "text.h"

#include <algorithm>
#include <map>
#include <set>

namespace basset {
namespace {
constexpr std::size_t TimeSample = 500; // rows to look at when searching for times

bool looksLikeDate(std::string_view text)
{
    const auto reading = readWhen(text, DateOrder::MonthFirst);
    return reading.result == WhenReading::Read || reading.dayFirstWorks;
}

std::string count(std::size_t number, const char *one, const char *many)
{
    return std::to_string(number) + ' ' + (number == 1 ? one : many);
}

FileError fileError(std::string_view bytes)
{
    if (trimmed(bytes).empty())
        return {"This file is empty", "Choose a file that has records in it."};
    if (startsWith(bytes, "PK\x03\x04") || startsWith(bytes, "\xd0\xcf\x11\xe0"))
        return {"This looks like a spreadsheet file, which the app can't read yet",
                "Open it in the program it came from, save it as CSV, and import that file."};
    if (startsWith(bytes, "%PDF"))
        return {"This is a PDF, which the app can't read",
                "Get the same records as a CSV file, and import that file."};
    const bool wide = startsWith(bytes, "\xff\xfe") || startsWith(bytes, "\xfe\xff");
    if (!wide && bytes.find('\0') != bytes.npos)
        return {"This is not a text file", "Choose a CSV file. Most programs can save one."};
    return {};
}

FileError tableError(const CsvTable &table)
{
    if (table.unclosedQuoteLine)
        return {"Line " + std::to_string(table.unclosedQuoteLine)
                    + " has a quotation mark that never closes",
                "Add the missing quotation mark at the end of that text, or remove the one at its "
                "start, then import the file again."};
    if (std::any_of(table.names.begin(), table.names.end(), looksLikeDate))
        return {"The first line holds a record, not column names",
                "Add a first line that names each column, such as Date and Mood, then import the "
                "file again."};
    if (table.rows.empty())
        return {"This file has column names but no records",
                "Add at least one line with a date and a value, then import the file again."};
    return {};
}

// Spreadsheets often leave empty columns at the end. They hold nothing.
void dropEmptyEnd(CsvTable &table)
{
    while (table.names.size() > 1 && table.names.back().empty()) {
        const std::size_t last = table.names.size() - 1;
        if (std::any_of(table.rows.begin(), table.rows.end(),
                        [last](const CsvRow &row) { return !row.cell(last).empty(); }))
            break;
        table.names.pop_back();
    }
    for (CsvRow &row : table.rows) {
        while (row.cells.size() > table.names.size() && row.cells.back().empty())
            row.cells.pop_back();
    }
}
}

// The same text for equal values, such as 7 and 7.0.
static std::string comparable(const std::string &text, const Reading &reading)
{
    const auto value = reading.value(text);
    return value ? plain(*value, 17) : text;
}

ImportDraft ImportDraft::read(std::string_view bytes, FileError &error, ZoneOffset zone)
{
    ImportDraft draft;
    draft.m_zone = std::move(zone);
    error = fileError(bytes);
    if (!error.title.empty())
        return draft;
    const std::string text = decoded(bytes);
    const std::string_view start = trimmed(text);
    if (startsWith(start, "{") || startsWith(start, "[")) {
        error = {"This looks like a JSON file, which the app can't read yet",
                 "Get the same records as a CSV file, and import that file."};
        return draft;
    }
    draft.m_table = readCsv(text);
    error = tableError(draft.m_table);
    if (!error.title.empty())
        return draft;

    dropEmptyEnd(draft.m_table);
    draft.nameColumns();
    const std::size_t dates = draft.findDateColumns();
    if (dates == None)
        error = {"No column in this file holds dates",
                 "Every record needs a date. Add a column named Date, with dates written like "
                 "2026-05-05, then import the file again."};
    else if (draft.m_names.size() == 1)
        error = {"This file holds dates and nothing else",
                 "Add a second column with what you recorded on each date, then import the file "
                 "again."};
    if (!error.title.empty())
        return draft;

    for (std::size_t i = 0; i < draft.m_names.size(); ++i) {
        Reading reading;
        reading.name = draft.m_names[i];
        takeUnitFromName(reading);
        // Where commas are decimal points, files are separated by semicolons.
        reading.decimalComma = draft.m_table.separator == ';';
        std::vector<std::string_view> values;
        values.reserve(draft.m_table.rows.size());
        for (const CsvRow &row : draft.m_table.rows)
            values.push_back(row.cell(i));
        draft.facts.push_back(lookAt(values, reading));
        guess(reading, draft.facts.back());
        draft.readings.push_back(std::move(reading));
    }
    draft.m_dateColumnIsKnown = draft.m_dateColumns.size() == 1;
    draft.readDatesFrom(dates);
    return draft;
}

void ImportDraft::nameColumns()
{
    std::set<std::string> used;
    for (std::size_t i = 0; i < m_table.names.size(); ++i) {
        const std::string wanted = m_table.names[i].empty() ? "Column " + std::to_string(i + 1)
                                                            : simplified(m_table.names[i]);
        std::string name = wanted;
        for (int n = 2; !used.insert(lower(name)).second; ++n)
            name = wanted + ' ' + std::to_string(n);
        m_names.push_back(name);
    }
}

std::size_t ImportDraft::findDateColumns()
{
    struct Candidate { std::size_t column, dates; double score; };
    std::vector<Candidate> candidates;
    std::size_t most = 0;
    for (std::size_t i = 0; i < m_names.size(); ++i) {
        // Every row counts here, so that no second date column goes unnoticed.
        std::size_t dates = 0;
        std::size_t filled = 0;
        for (const CsvRow &row : m_table.rows) {
            const std::string_view cell = row.cell(i);
            filled += !cell.empty();
            dates += looksLikeDate(cell);
        }
        if (dates == 0 || dates * 2 < filled)
            continue;
        const bool named = containsAny(lower(m_names[i]), {"date", "day", "time", "when", "start"});
        candidates.push_back({i, dates, static_cast<double>(dates) / static_cast<double>(filled) + (named ? 0.3 : 0)});
        most = std::max(most, dates);
    }
    // Every record needs a date. A column that is mostly blank can't give them one
    // when another column can.
    const std::size_t rows = m_table.rows.size();
    std::size_t likeliest = None;
    double best = 0;
    for (const Candidate &candidate : candidates) {
        if (candidate.dates * 2 < rows && most * 2 >= rows)
            continue;
        m_dateColumns.push_back(candidate.column);
        if (candidate.score > best) {
            best = candidate.score;
            likeliest = candidate.column;
        }
    }
    return likeliest;
}

void ImportDraft::setDateColumn(std::size_t column)
{
    m_dateColumnIsKnown = true;
    readDatesFrom(column);
}

void ImportDraft::readDatesFrom(std::size_t column)
{
    m_dateColumn = column;
    m_timeColumn = None;
    const std::size_t rows = std::min(TimeSample, m_table.rows.size());
    bool hasTimes = false;
    for (std::size_t r = 0; r < rows && !hasTimes; ++r) {
        const std::string_view cell = m_table.rows[r].cell(column);
        hasTimes = !readWhen(cell, DateOrder::MonthFirst).when.isWholeDay()
            || !readWhen(cell, DateOrder::DayFirst).when.isWholeDay();
    }
    // Some files keep the time of day in a column of its own.
    for (std::size_t i = 0; i < m_names.size() && !hasTimes && m_timeColumn == None; ++i) {
        int times = 0;
        int filled = 0;
        for (std::size_t r = 0; r < rows; ++r) {
            const std::string_view cell = m_table.rows[r].cell(i);
            filled += !cell.empty();
            times += readTime(cell).has_value();
        }
        if (i != column && containsAny(lower(m_names[i]), {"time", "hour"}) && times * 2 > filled)
            m_timeColumn = i;
    }
    m_dateOrder = findDateOrder();
    readDates();
}

void ImportDraft::setDateOrder(DateOrder order)
{
    m_dateOrder = order;
    readDates();
}

std::optional<DateOrder> ImportDraft::findDateOrder()
{
    // Each date that can be read only one way is a vote for that order.
    int monthFirst = 0;
    int dayFirst = 0;
    m_exampleDate.clear();
    for (const CsvRow &row : m_table.rows) {
        const std::string_view cell = row.cell(m_dateColumn);
        const auto reading = readWhen(cell, DateOrder::MonthFirst);
        if (!reading.allNumbers)
            continue;
        monthFirst += reading.monthFirstWorks && !reading.dayFirstWorks;
        dayFirst += reading.dayFirstWorks && !reading.monthFirstWorks;
        if (m_exampleDate.empty() && reading.monthFirstWorks && reading.dayFirstWorks
            && reading.when.day != readWhen(cell, DateOrder::DayFirst).when.day)
            m_exampleDate = cell;
    }
    if (monthFirst == 0 && dayFirst == 0 && !m_exampleDate.empty())
        return std::nullopt;
    m_exampleDate.clear();
    return dayFirst > monthFirst ? DateOrder::DayFirst : DateOrder::MonthFirst;
}

void ImportDraft::readDates()
{
    m_dates.clear();
    m_dates.reserve(m_table.rows.size());
    for (const CsvRow &row : m_table.rows) {
        auto reading = readWhen(row.cell(m_dateColumn), m_dateOrder.value_or(DateOrder::MonthFirst),
                                m_zone);
        const auto time = m_timeColumn == None ? std::nullopt : readTime(row.cell(m_timeColumn));
        if (time && reading.result == WhenReading::Read)
            reading.when.milliseconds = *time;
        m_dates.push_back(reading);
    }
}

std::vector<Problem> ImportDraft::check() const
{
    std::vector<Problem> problems;
    // For each column, the row where each time was first given a value.
    std::vector<std::map<When, const CsvRow *>> seen(m_names.size());

    for (std::size_t r = 0; r < m_table.rows.size(); ++r) {
        const CsvRow &row = m_table.rows[r];
        const auto add = [&](const std::string &title, const std::string &fix, bool aboutValue = false) {
            problems.push_back({row.line, "Line " + std::to_string(row.line) + ' ' + title, fix, row.text,
                                aboutValue});
        };
        // With another date column to choose, that one may be right.
        const bool canSwitch = m_dateColumns.size() > 1;
        const std::string inDates = " in the " + m_names[m_dateColumn] + " column.";
        if (row.cells.size() != m_names.size()) {
            const bool many = row.cells.size() > m_names.size();
            add(many ? "has too many columns" : "has too few columns",
                "It has " + count(row.cells.size(), "value", "values") + " where the first line has "
                    + count(m_names.size(), "name", "names") + ". "
                    + (many ? "Text that contains the separator needs quotation marks around it."
                            : "Leave a value blank if there is none, but keep its separator."));
            continue;
        }
        if (row.cells[m_dateColumn].empty()) {
            add("has no date", "Type the date" + inDates, canSwitch);
            continue;
        }
        if (m_dates[r].result == WhenReading::NotARealDate) {
            add("has a date or time that does not exist", "Correct it" + inDates, canSwitch);
            continue;
        }
        if (m_dates[r].result == WhenReading::Unreadable) {
            add("has a date that the app can't read",
                "Write it like 2026-05-05 or May 5, 2026" + inDates
                    + " A time can follow, such as 2026-05-05 21:30.", canSwitch);
            continue;
        }
        if (m_timeColumn != None && !row.cells[m_timeColumn].empty()
            && !readTime(row.cells[m_timeColumn])) {
            add("has a time that the app can't read",
                "Write it like 21:30 or 9:30 PM in the " + m_names[m_timeColumn] + " column.",
                canSwitch);
            continue;
        }

        for (std::size_t i = 0; i < m_names.size(); ++i) {
            const std::string &cell = row.cells[i];
            const Reading &column = readings[i];
            if (column.kind == Kind::Medication && !isDateOrTime(i) && !cell.empty() && !readDose(cell, column)) {
                add("has a value in " + m_names[i] + " that is not a dose",
                    "Write it like 20 mg, taken or skipped, or leave it blank if nothing was recorded.", true);
                continue;
            }
            if (isDateOrTime(i) || cell.empty() || !(column.canBeCharted() || column.kind == Kind::YesNo))
                continue;
            const auto value = column.value(cell);
            const std::string blank = ", or leave it blank if nothing was recorded.";
            if (!value && column.kind == Kind::Number) {
                add("has a value in " + m_names[i] + " that is not a number", "Type a number" + blank, true);
            } else if (!value && column.kind == Kind::YesNo) {
                add("has a value in " + m_names[i] + " that is not yes or no", "Type yes or no" + blank, true);
            } else if (!value) {
                add("has a value in " + m_names[i] + " that is not on the mood scale",
                    "Use a number from " + plain(column.low) + " to " + plain(column.high)
                        + " or a name such as Slightly Pleasant" + blank, true);
            } else if (column.kind == Kind::Number
                       || (column.kind == Kind::YesNo && !column.detail && m_dates[r].when.isWholeDay())) {
                // A day can have several of these, and the reading says how they become one.
            } else if (const auto [first, isNew] = seen[i].emplace(m_dates[r].when, &row);
                       !isNew && column.value(first->second->cells[i]) != value) {
                add("gives a second value in " + m_names[i] + " for the same time as line "
                        + std::to_string(first->second->line),
                    "Remove the wrong one of the two lines, or add the time of day to both.", true);
            }
        }
    }
    return problems;
}

bool ImportDraft::keepsRepeats(const Reading &reading) const
{
    const bool addUp = reading.kind == Kind::Number && combineOf(reading) == Combine::Total;
    return addUp ? repeatsCount.value_or(true) : !holdsOneValue(reading.kind);
}

std::vector<Record> ImportDraft::records(std::size_t column, const Reading &reading) const
{
    return records(column, keepsRepeats(reading));
}

std::vector<Record> ImportDraft::records(std::size_t column, bool withRepeats) const
{
    std::vector<Record> records;
    for (std::size_t r = 0; r < m_table.rows.size(); ++r) {
        const std::string_view cell = m_table.rows[r].cell(column);
        if (!cell.empty())
            records.push_back({m_dates[r].when, std::string(cell)});
    }
    std::stable_sort(records.begin(), records.end(),
                     [](const Record &a, const Record &b) { return a.when < b.when; });
    if (!withRepeats) {
        std::set<std::string> seen; // at the time of the last record that was kept
        const Record *last = nullptr;
        std::vector<Record> kept;
        kept.reserve(records.size());
        for (Record &record : records) {
            if (!last || last->when < record.when)
                seen.clear();
            if (!seen.insert(comparable(record.text, readings[column])).second)
                continue;
            kept.push_back(std::move(record));
            last = &kept.back();
        }
        return kept;
    }
    return records;
}

int ImportDraft::timesWithSeveral(std::size_t column) const
{
    int times = 0;
    const std::vector<Record> all = records(column, true);
    for (std::size_t i = 1; i < all.size(); ++i)
        times += all[i].when == all[i - 1].when && (i < 2 || !(all[i].when == all[i - 2].when));
    return times;
}

std::optional<Record> ImportDraft::firstRepeat(std::size_t column) const
{
    std::set<std::string> seen;
    const std::vector<Record> all = records(column, true);
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (i > 0 && all[i - 1].when < all[i].when)
            seen.clear();
        if (!seen.insert(comparable(all[i].text, readings[column])).second)
            return all[i];
    }
    return std::nullopt;
}

std::vector<DataSet> ImportDraft::dataSets() const
{
    std::vector<DataSet> sets;
    for (std::size_t i = 0; i < m_names.size(); ++i) {
        if (isDateOrTime(i) || readings[i].kind == Kind::LeaveOut)
            continue;
        DataSet set;
        set.reading = readings[i];
        set.column = m_names[i];
        set.records = records(i, set.reading);
        if (const auto it = aboutDay.find(i); it != aboutDay.end())
            set.aboutDay = it->second;
        sets.push_back(std::move(set));
    }
    return sets;
}

}
