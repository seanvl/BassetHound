// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "importer.h"

#include "project.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace {
constexpr int MostCategories = 20;
constexpr int DateSample = 500; // rows to look at when searching for the dates

QString tr(const char *text)
{
    return QCoreApplication::translate("Import", text);
}

bool nameHas(const QString &name, std::initializer_list<const char *> words)
{
    return std::any_of(words.begin(), words.end(), [&](const char *word) {
        return name.contains(QLatin1String(word), Qt::CaseInsensitive);
    });
}

bool looksLikeDate(const QString &text)
{
    const auto reading = readWhen(text, DateOrder::MonthFirst);
    return reading.result == WhenReading::Read || reading.dayFirstWorks;
}
}

bool ColumnFacts::fits(Kind kind) const
{
    switch (kind) {
    case Kind::Mood:
        return (numbers + levels) * 2 > filled;
    case Kind::Number:
        return numbers * 2 > filled;
    case Kind::YesNo:
        return yesNos * 2 > filled;
    case Kind::Category:
    case Kind::Note:
    case Kind::LeaveOut:
        break;
    }
    return true;
}

ColumnFacts lookAt(const QStringList &values, const Reading &reading)
{
    ColumnFacts facts;
    QSet<QString> seen;
    for (const QString &value : values) {
        if (value.isEmpty())
            continue;
        ++facts.filled;
        if (const auto number = reading.number(value)) {
            facts.lowest = facts.numbers ? std::min(facts.lowest, *number) : *number;
            facts.highest = facts.numbers ? std::max(facts.highest, *number) : *number;
            facts.wholeNumbers = facts.wholeNumbers && std::floor(*number) == *number;
            ++facts.numbers;
        }
        facts.levels += moodLevelFromName(value).has_value();
        facts.yesNos += Reading::yesNo(value).has_value();
        if (seen.size() <= MostCategories && !seen.contains(value)) {
            seen.insert(value);
            if (facts.samples.size() < 4)
                facts.samples.append(value);
        }
    }
    facts.distinct = seen.size();
    return facts;
}

static void guessMoodScale(Reading &reading, const ColumnFacts &facts)
{
    // The usual scales, smallest first. The first one that holds every value wins.
    static const QList<QPair<double, double>> scales{{-1, 1}, {1, 5}, {1, 7}, {1, 10}, {0, 10},
                                                     {-3, 3}, {-5, 5}, {0, 100}, {-100, 100}};
    for (const auto &[low, high] : scales) {
        // Whole numbers above zero are never a scale from -1 to 1.
        if (high == 1 && facts.wholeNumbers && facts.lowest >= 0)
            continue;
        if (facts.numbers == 0 || (facts.lowest >= low && facts.highest <= high)) {
            reading.low = low;
            reading.high = high;
            return;
        }
    }
    reading.low = facts.lowest;
    reading.high = facts.highest;
}

void guess(Reading &reading, const ColumnFacts &facts)
{
    const QString name = reading.name.toLower();
    guessMoodScale(reading, facts);
    if (facts.filled == 0)
        reading.kind = Kind::LeaveOut;
    else if (nameHas(name, {"note", "comment", "remark"}))
        reading.kind = Kind::Note;
    else if (facts.levels * 2 > facts.filled
             || (nameHas(name, {"mood", "feeling", "valence"}) && facts.fits(Kind::Mood)))
        reading.kind = Kind::Mood;
    else if (facts.fits(Kind::YesNo) && facts.distinct <= 6)
        reading.kind = Kind::YesNo;
    else if (facts.fits(Kind::Number))
        reading.kind = Kind::Number;
    else if (facts.distinct <= MostCategories && facts.filled >= 2 * facts.distinct)
        reading.kind = Kind::Category;
    else
        reading.kind = Kind::Note;

    // Prices keep their meaning when several fall on one day, and counts add up.
    if (name == u"open")
        reading.combine = Combine::First;
    else if (name == u"high")
        reading.combine = Combine::Highest;
    else if (name == u"low")
        reading.combine = Combine::Lowest;
    else if (name == u"close")
        reading.combine = Combine::Last;
    else if (nameHas(name, {"steps"}))
        reading.combine = Combine::Total;
}

ImportDraft ImportDraft::read(const QByteArray &bytes, const QString &fileName, FileError *error)
{
    ImportDraft draft;
    draft.fileName = fileName;
    const auto fail = [&](const QString &title, const QString &fix) {
        *error = {title, fix};
        return draft;
    };

    const QString saveAsCsv = tr("Open it in the program it came from, save it as CSV, and import that file.");
    const bool wide = bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff");
    if (bytes.trimmed().isEmpty())
        return fail(tr("This file is empty"), tr("Choose a file that has records in it."));
    if (bytes.startsWith("PK\x03\x04") || bytes.startsWith("\xd0\xcf\x11\xe0"))
        return fail(tr("This looks like a spreadsheet file, which the app can't read yet"), saveAsCsv);
    if (bytes.startsWith("%PDF"))
        return fail(tr("This is a PDF, which the app can't read"),
                    tr("Get the same records as a CSV file, and import that file."));
    if (!wide && bytes.contains('\0'))
        return fail(tr("This is not a text file"), tr("Choose a CSV file. Most programs can save one."));

    const QString text = decodeText(bytes);
    const QString start = text.left(100).trimmed();
    if (start.startsWith(u'{') || start.startsWith(u'['))
        return fail(tr("This looks like a JSON file, which the app can't read yet"),
                    tr("Get the same records as a CSV file, and import that file."));

    draft.m_table = readCsv(text);
    CsvTable &table = draft.m_table;
    if (table.unclosedQuoteLine)
        return fail(tr("Line %1 has a quotation mark that never closes").arg(table.unclosedQuoteLine),
                    tr("Add the missing quotation mark at the end of that text, or remove the one at "
                       "its start, then import the file again."));
    if (std::any_of(table.names.cbegin(), table.names.cend(), looksLikeDate))
        return fail(tr("The first line holds a record, not column names"),
                    tr("Add a first line that names each column, such as Date%1Mood, then import the "
                       "file again.").arg(table.separator));
    if (table.rows.isEmpty())
        return fail(tr("This file has column names but no records"),
                    tr("Add at least one line with a date and a value, then import the file again."));

    // Spreadsheets often leave empty columns at the end. They hold nothing.
    while (table.names.size() > 1 && table.names.last().isEmpty()) {
        const auto last = table.names.size() - 1;
        const bool used = std::any_of(table.rows.cbegin(), table.rows.cend(), [last](const CsvRow &row) {
            return !row.cells.value(last).isEmpty();
        });
        if (used)
            break;
        table.names.removeLast();
    }
    for (CsvRow &row : table.rows) {
        while (row.cells.size() > table.names.size() && row.cells.last().isEmpty())
            row.cells.removeLast();
    }

    // Every column gets a name of its own.
    for (int i = 0; i < table.names.size(); ++i) {
        const QString wanted = table.names[i].isEmpty() ? tr("Column %1").arg(i + 1)
                                                        : table.names[i].simplified();
        QString name = wanted;
        for (int n = 2; draft.columnNames.contains(name, Qt::CaseInsensitive); ++n)
            name = wanted + u' ' + QString::number(n);
        draft.columnNames.append(name);
    }

    // The dates are in the column where most of the values read as dates.
    const auto sample = std::min<qsizetype>(DateSample, table.rows.size());
    double best = 0;
    for (int i = 0; i < draft.columnNames.size(); ++i) {
        int dates = 0;
        int filled = 0;
        for (qsizetype r = 0; r < sample; ++r) {
            const QString cell = table.rows[r].cells.value(i);
            filled += !cell.isEmpty();
            dates += looksLikeDate(cell);
        }
        const bool named = nameHas(draft.columnNames[i], {"date", "day", "time", "when", "start"});
        const double score = filled ? double(dates) / filled + (named ? 0.3 : 0) : 0;
        if (dates * 2 >= filled && dates > 0 && score > best) {
            best = score;
            draft.dateColumn = i;
        }
    }
    if (draft.dateColumn < 0)
        return fail(tr("No column in this file holds dates"),
                    tr("Every record needs a date. Add a column named Date, with dates written like "
                       "2026-05-05, then import the file again."));
    if (draft.columnNames.size() == 1)
        return fail(tr("This file holds dates and nothing else"),
                    tr("Add a second column with what you recorded on each date, then import the file "
                       "again."));

    for (int i = 0; i < draft.columnNames.size(); ++i) {
        Reading reading;
        reading.name = draft.columnNames[i];
        // A name such as "Weight (kg)" holds the unit too.
        static const QRegularExpression withUnit(QStringLiteral(R"(^(.*\S)\s*\(([^()]{1,12})\)$)"));
        if (const auto match = withUnit.match(reading.name); match.hasMatch()) {
            reading.name = match.captured(1);
            reading.unit = match.captured(2);
        }
        // Where commas are decimal points, files are separated by semicolons.
        reading.decimalComma = table.separator == u';';
        const ColumnFacts facts = lookAt(draft.column(i), reading);
        guess(reading, facts);
        draft.readings.append(reading);
        draft.facts.append(facts);
    }
    draft.setDateColumn(draft.dateColumn);
    return draft;
}

void ImportDraft::setDateColumn(int column)
{
    dateColumn = column;
    timeColumn = -1;
    bool hasTimes = false;
    const auto sample = std::min<qsizetype>(DateSample, m_table.rows.size());
    for (qsizetype r = 0; r < sample; ++r) {
        const QString cell = m_table.rows[r].cells.value(column);
        hasTimes = hasTimes || readWhen(cell, DateOrder::MonthFirst).when.time.isValid()
            || readWhen(cell, DateOrder::DayFirst).when.time.isValid();
    }
    // Some files keep the time of day in a column of its own.
    for (int i = 0; i < columnNames.size() && !hasTimes && timeColumn < 0; ++i) {
        int times = 0;
        int filled = 0;
        for (qsizetype r = 0; r < sample; ++r) {
            const QString cell = m_table.rows[r].cells.value(i);
            filled += !cell.isEmpty();
            times += readTime(cell).has_value();
        }
        if (i != column && nameHas(columnNames[i], {"time", "hour"}) && times * 2 > filled)
            timeColumn = i;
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
        const QString cell = row.cells.value(dateColumn);
        if (cell.size() < 6 || cell[4] == u'-') // 2026-05-05 is never in doubt
            continue;
        const auto month = readWhen(cell, DateOrder::MonthFirst);
        if (!month.allNumbers)
            continue;
        monthFirst += month.monthFirstWorks && !month.dayFirstWorks;
        dayFirst += month.dayFirstWorks && !month.monthFirstWorks;
        if (m_exampleDate.isEmpty() && month.monthFirstWorks && month.dayFirstWorks
            && month.when.day != readWhen(cell, DateOrder::DayFirst).when.day)
            m_exampleDate = cell;
    }
    if (monthFirst == 0 && dayFirst == 0 && !m_exampleDate.isEmpty())
        return std::nullopt;
    m_exampleDate.clear();
    return dayFirst > monthFirst ? DateOrder::DayFirst : DateOrder::MonthFirst;
}

QStringList ImportDraft::column(int index) const
{
    QStringList values;
    values.reserve(m_table.rows.size());
    for (const CsvRow &row : m_table.rows)
        values.append(row.cells.value(index));
    return values;
}

void ImportDraft::readDates()
{
    m_dates.clear();
    m_dates.reserve(m_table.rows.size());
    for (const CsvRow &row : m_table.rows) {
        auto reading = readWhen(row.cells.value(dateColumn), m_dateOrder.value_or(DateOrder::MonthFirst));
        if (timeColumn >= 0 && reading.result == WhenReading::Read) {
            if (const auto time = readTime(row.cells.value(timeColumn)))
                reading.when.time = *time;
        }
        m_dates.append(reading);
    }
}

QList<Problem> ImportDraft::check() const
{
    QList<Problem> problems;
    // For each column, the line and row where a time was first given a value.
    QList<QHash<QString, const CsvRow *>> seen(columnNames.size());
    const QString dates = columnNames[dateColumn];

    for (qsizetype r = 0; r < m_table.rows.size(); ++r) {
        const CsvRow &row = m_table.rows[r];
        const auto add = [&](const QString &title, const QString &fix, bool aboutValue = false) {
            problems.append({row.line, tr("Line %1 ").arg(row.line) + title, fix, row.text, aboutValue});
        };
        if (row.cells.size() != columnNames.size()) {
            const bool many = row.cells.size() > columnNames.size();
            add(many ? tr("has too many columns") : tr("has too few columns"),
                tr("It has %1 where the first line has %2. %3").arg(row.cells.size())
                    .arg(columnNames.size())
                    .arg(many ? tr("Text that contains the separator needs quotation marks around it.")
                              : tr("Leave a value blank if there is none, but keep its separator.")));
            continue;
        }
        if (row.cells[dateColumn].isEmpty()) {
            add(tr("has no date"), tr("Type the date in the %1 column.").arg(dates));
            continue;
        }
        const WhenReading &reading = m_dates[r];
        if (reading.result == WhenReading::NotARealDate) {
            add(tr("has a date or time that does not exist"),
                tr("Correct it in the %1 column.").arg(dates));
            continue;
        }
        if (reading.result == WhenReading::Unreadable) {
            add(tr("has a date that the app can't read"),
                tr("Write it like 2026-05-05 or May 5, 2026 in the %1 column. A time can follow, "
                   "such as 2026-05-05 21:30.").arg(dates));
            continue;
        }
        if (timeColumn >= 0 && !row.cells[timeColumn].isEmpty() && !readTime(row.cells[timeColumn])) {
            add(tr("has a time that the app can't read"),
                tr("Write it like 21:30 or 9:30 PM in the %1 column.").arg(columnNames[timeColumn]));
            continue;
        }

        const QString when = reading.when.toString();
        for (int i = 0; i < columnNames.size(); ++i) {
            const QString &cell = row.cells[i];
            const Reading &column = readings[i];
            if (isDateOrTime(i) || cell.isEmpty() || !(column.canBeCharted() || column.kind == Kind::YesNo))
                continue;
            if (column.kind == Kind::Number && !column.number(cell)) {
                add(tr("has a value in %1 that is not a number").arg(columnNames[i]),
                    tr("Type a number, or leave it blank if nothing was recorded."), true);
            } else if (column.kind == Kind::YesNo && !Reading::yesNo(cell)) {
                add(tr("has a value in %1 that is not yes or no").arg(columnNames[i]),
                    tr("Type yes or no, or leave it blank if nothing was recorded."), true);
            } else if (column.kind == Kind::Mood && !column.mood(cell)) {
                add(tr("has a value in %1 that is not on the mood scale").arg(columnNames[i]),
                    tr("Use a number from %1 to %2, or a name such as Slightly Pleasant. Leave it "
                       "blank if nothing was recorded.").arg(column.low).arg(column.high), true);
            } else if (const CsvRow *first = seen[i].value(when)) {
                if (column.value(first->cells[i]) != column.value(cell))
                    add(tr("gives a second value in %1 for the same time as line %2")
                            .arg(columnNames[i]).arg(first->line),
                        tr("Remove the wrong one of the two lines, or add the time of day to both."), true);
            } else {
                seen[i].insert(when, &row);
            }
        }
    }
    return problems;
}

QList<DataSet> ImportDraft::dataSets() const
{
    QList<DataSet> sets;
    for (int i = 0; i < columnNames.size(); ++i) {
        if (isDateOrTime(i) || readings[i].kind == Kind::LeaveOut)
            continue;
        DataSet set;
        set.id = newId();
        set.reading = readings[i];
        set.source = fileName;
        // The same value twice at the same time counts once. Two events with the
        // same name at the same time are two events.
        const bool once = set.reading.canBeCharted() || set.reading.kind == Kind::YesNo;
        QSet<QString> seen;
        for (qsizetype r = 0; r < m_dates.size(); ++r) {
            const QString cell = m_table.rows[r].cells.value(i);
            if (cell.isEmpty())
                continue;
            const QString when = m_dates[r].when.toString();
            if (once && seen.contains(when))
                continue;
            seen.insert(when);
            set.records.append({m_dates[r].when, cell});
        }
        std::stable_sort(set.records.begin(), set.records.end(),
                         [](const Record &a, const Record &b) { return a.when < b.when; });
        sets.append(set);
    }
    return sets;
}
