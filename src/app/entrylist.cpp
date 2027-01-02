// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "entrylist.h"

#include "convert.h"
#include "logmodel.h"
#include "spans.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

namespace {
constexpr int EnoughAtFirst = 20; // entries that are open at the start, if the newest month has fewer

QString monthId(int year, int month)
{
    return QStringLiteral("%1-%2").arg(year).arg(month);
}

int decadeOf(int year)
{
    return year / 10 * 10;
}

QString decadeId(int year)
{
    return QStringLiteral("%1s").arg(decadeOf(year));
}
}

EntryList::EntryList(const LogModel &log, QObject *parent)
    : LongList(parent)
    , m_log(log)
{
}

std::vector<EntryList::Month> EntryList::readMonths() const
{
    std::vector<Month> months;
    const DataSet *set = m_log.listedSet();
    if (!set)
        return months;
    for (size_t place = set->records.size(); place-- > 0;) {
        const Day day = set->records[place].when.day;
        if (months.empty() || months.back().year != day.year() || months.back().month != day.month())
            months.push_back({day.year(), day.month(), int(place), int(place)});
        months.back().first = int(place);
    }
    return months;
}

// Which headings there are.
void EntryList::arrange(const std::vector<Month> &months)
{
    m_hasYears = m_hasDecades = false;
    if (months.empty())
        return;
    const Month &newest = months.front();
    const Month &oldest = months.back();
    // Within twelve months, no name of a month comes twice.
    m_hasYears = (newest.year - oldest.year) * 12 + newest.month - oldest.month >= 12;
    m_hasDecades = newest.year - oldest.year >= 10;
}

QString EntryList::about() const
{
    const DataSet *set = m_log.listedSet();
    if (!set || set->records.empty())
        return {};
    return set->source.empty() ? tr("%1, newest first").arg(entries(*set))
                               : tr("%1 from %2, newest first").arg(entries(*set), toQt(set->source));
}

void EntryList::setColumns(int columns)
{
    if (columns == m_columns || columns < 1)
        return;
    m_columns = columns;
    update();
}

QVariantList EntryList::years() const
{
    QVariantList list;
    const std::vector<Month> months = readMonths();
    if (months.empty())
        return list;
    auto month = months.rbegin();
    for (int year = month->year; year <= months.front().year; ++year) {
        QVariantList counts;
        int count = 0;
        for (int number = 1; number <= 12; ++number) {
            const bool isThere = month != months.rend() && month->year == year && month->month == number;
            counts.append(isThere ? month->count() : 0);
            count += isThere ? month->count() : 0;
            if (isThere)
                ++month;
        }
        list.append(QVariantMap{{QStringLiteral("year"), year}, {QStringLiteral("count"), count}, {QStringLiteral("months"), counts}});
    }
    return list;
}

int EntryList::goTo(int year, int month)
{
    const QString id = monthId(year, month);
    const std::vector<Month> months = readMonths();
    if (std::none_of(months.begin(), months.end(), [&](const Month &one) { return one.year == year && one.month == month; }))
        return -1;
    QStringList groups{id};
    if (m_hasYears)
        groups.append(QString::number(year));
    if (m_hasDecades)
        groups.append(decadeId(year));
    for (const QString &group : groups) {
        if (!isShown(group))
            toggle(group);
    }
    for (int row = 0; row < rowCount(); ++row) {
        if (index(row).data(GroupRole) == id)
            return row;
    }
    return -1;
}

void EntryList::startOver()
{
    m_startOpen.clear();
    const std::vector<Month> months = readMonths();
    int shown = 0;
    for (const Month &month : months) {
        if (shown >= EnoughAtFirst)
            break;
        shown += month.count();
        m_startOpen << monthId(month.year, month.month) << QString::number(month.year) << decadeId(month.year);
    }
    LongList::startOver();
}

LongList::Row EntryList::heading(const QString &id, const QString &name, int count, int level, bool isWhole) const
{
    const QString number = QLocale().toString(count);
    return {{}, name, {}, !isWhole ? number : count == 1 ? tr("1 entry") : tr("%1 entries").arg(number), level, id,
            isShown(id) ? QStringLiteral("open") : QStringLiteral("closed")};
}

std::vector<LongList::Row> EntryList::makeRows()
{
    const std::vector<Month> months = readMonths();
    arrange(months);
    const DataSet *set = m_log.listedSet();
    m_total = set ? int(set->records.size()) : 0;
    // Without headings for the years, the name of a month has to say it if there are two.
    const bool namesYear = !m_hasYears && !months.empty() && months.front().year != months.back().year;
    const QLocale locale;
    const int yearLevel = m_hasDecades ? 1 : 0;
    const int monthLevel = m_hasYears ? yearLevel + 1 : 0;

    std::vector<Row> rows;
    for (auto month = months.begin(); month != months.end(); ++month) {
        const bool isFirst = month == months.begin();
        const auto countWhile = [&](const auto &isSame) {
            int count = 0;
            for (auto one = month; one != months.end() && isSame(*one); ++one)
                count += one->count();
            return count;
        };
        if (m_hasDecades && (isFirst || decadeOf(std::prev(month)->year) != decadeOf(month->year))) {
            rows.push_back(heading(decadeId(month->year), tr("%1s").arg(decadeOf(month->year)),
                                   countWhile([&](const Month &one) { return decadeOf(one.year) == decadeOf(month->year); }), 0, true));
        }
        if (m_hasDecades && !isShown(decadeId(month->year)))
            continue;
        const QString year = QString::number(month->year);
        if (m_hasYears && (isFirst || std::prev(month)->year != month->year))
            rows.push_back(heading(year, year, countWhile([&](const Month &one) { return one.year == month->year; }), yearLevel, true));
        if (m_hasYears && !isShown(year))
            continue;
        const QString id = monthId(month->year, month->month);
        const QString name = locale.standaloneMonthName(month->month);
        rows.push_back(heading(id, namesYear ? tr("%1 %2").arg(name, year) : name, month->count(), monthLevel, !m_hasYears));
        if (isShown(id))
            addEntries(rows, *month, monthLevel);
    }
    return rows;
}

void EntryList::addEntries(std::vector<Row> &rows, const Month &month, int level) const
{
    const DataSet &set = *m_log.listedSet();
    const auto cellsOf = [&](int place) {
        const QVariantMap entry = m_log.listedEntry(place);
        const auto text = [&](const char *name) { return entry[QLatin1String(name)].toString(); };
        const QDate day = toQt(set.records[size_t(place)].when.day);
        const bool isSpan = text("time").isEmpty() && holdsSpans(set);
        const QString from = text("from");
        return QStringList{QString::number(place), QLocale().toString(day, QStringLiteral("ddd d")), text("time"),
                           isSpan ? text("when") : text("value"),
                           // Most are from there, and the top of the screen says so.
                           isSpan ? text("value") : from == toQt(set.source) ? QString() : from,
                           text("level")};
    };
    const int each = (month.count() + m_columns - 1) / m_columns;
    for (int i = 0; i < each; ++i) {
        Row row;
        row.level = level;
        for (int place = month.last - i; place >= month.first; place -= each)
            row.cells += cellsOf(place);
        row.key = row.cells.constFirst();
        rows.push_back(std::move(row));
    }
}
