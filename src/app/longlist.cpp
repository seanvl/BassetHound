// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "longlist.h"

#include "convert.h"

#include <QCollator>
#include <QLocale>

#include <algorithm>

using namespace basset;

namespace {
constexpr size_t LongGroup = 8; // a longer one is cut short
constexpr size_t ShortGroup = 5; // to this
constexpr size_t ManyNames = 20; // more than this are split by their first letter
}

bool LongList::comesBefore(const QString &a, const QString &b)
{
    static const QCollator collator = [] {
        QCollator one;
        one.setNumericMode(true);
        one.setCaseSensitivity(Qt::CaseInsensitive);
        return one;
    }();
    return collator.compare(a, b) < 0;
}

QString LongList::name(const DataSet &set)
{
    const QString name = toQt(set.reading.name);
    return name.isEmpty() ? tr("(no name)") : name;
}

QString LongList::entries(const DataSet &set)
{
    return set.records.size() == 1 ? tr("1 entry")
                                   : tr("%1 entries").arg(QLocale().toString(qulonglong(set.records.size())));
}

QString LongList::days(const DataSet &set, const QString &format)
{
    if (set.records.empty())
        return {};
    const QLocale locale;
    const QString first = locale.toString(toQt(set.records.front().when.day), format);
    const QString last = locale.toString(toQt(set.records.back().when.day), format);
    return first == last ? first : tr("%1 to %2").arg(first, last);
}

bool LongList::Row::operator==(const Row &other) const
{
    return key == other.key && name == other.name && about == other.about && count == other.count
        && level == other.level && group == other.group && fold == other.fold && isMore == other.isMore
        && isMemory == other.isMemory && isTicked == other.isTicked && cells == other.cells;
}

LongList::LongList(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LongList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QHash<int, QByteArray> LongList::roleNames() const
{
    return {{KeyRole, "key"}, {NameRole, "name"}, {AboutRole, "about"}, {CountRole, "count"}, {LevelRole, "level"},
            {GroupRole, "group"}, {FoldRole, "fold"}, {MoreRole, "isMore"}, {MemoryRole, "isMemory"}, {TickedRole, "isTicked"}, {CellsRole, "cells"}};
}

QVariant LongList::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Row &row = m_rows[size_t(index.row())];
    switch (role) {
    case KeyRole:
        return row.key;
    case NameRole:
        return row.name;
    case AboutRole:
        return row.about;
    case CountRole:
        return row.count;
    case LevelRole:
        return row.level;
    case GroupRole:
        return row.group;
    case FoldRole:
        return row.fold;
    case MoreRole:
        return row.isMore;
    case MemoryRole:
        return row.isMemory;
    case TickedRole:
        return row.isTicked;
    case CellsRole:
        return row.cells;
    }
    return {};
}

QList<LongList::Range> LongList::byLetter(QStringList names)
{
    std::sort(names.begin(), names.end(), comesBefore);
    const auto letter = [](const QString &name) { return name.left(1).toUpper(); };
    const qsizetype enough = std::max<qsizetype>(5, (names.size() + 5) / 6);
    QList<Range> ranges;
    for (const QString &name : names) {
        // Names with the same first letter stay together.
        if (ranges.isEmpty() || (ranges.last().names.size() >= enough && letter(ranges.last().names.last()) != letter(name)))
            ranges.append(Range{});
        ranges.last().names.append(name);
    }
    if (ranges.size() > 1 && ranges.last().names.size() < 3) {
        const Range few = ranges.takeLast();
        ranges.last().names += few.names;
    }
    for (Range &range : ranges) {
        const QString first = letter(range.names.first());
        const QString last = letter(range.names.last());
        range.title = first == last ? first : tr("%1 to %2").arg(first, last);
    }
    return ranges;
}

QString LongList::keyOf(const DataSet &set) const
{
    return toQt(set.id);
}

QString LongList::counted(const QStringList &keys) const
{
    return QLocale().toString(keys.size());
}

bool LongList::isOpen(const QString &group, bool startsClosed) const
{
    return m_turned.contains(group) == startsClosed;
}

void LongList::add(std::vector<Row> &rows, const Group &group, std::vector<Row> things)
{
    if (isSearch()) {
        things.erase(std::remove_if(things.begin(), things.end(), [this](const Row &row) {
            return !row.name.contains(m_search.simplified(), Qt::CaseInsensitive);
        }), things.end());
    }
    m_found += int(things.size());
    if (things.empty())
        return;
    QStringList &members = m_members[group.id];
    for (Row &row : things) {
        row.isTicked = isTicked(row.key);
        members.append(row.key);
    }
    const bool opened = isSearch() || isOpen(group.id, group.startsClosed);
    const QString count = counted(members);
    Row heading{{}, group.name, {}, group.count.isEmpty() || countsAreWhole() ? count : tr("%1, %2").arg(count, group.count), group.level,
                group.id, {}};
    if (!isSearch())
        heading.fold = opened ? QStringLiteral("open") : QStringLiteral("closed");
    rows.push_back(std::move(heading));
    if (opened)
        addBelow(rows, group, std::move(things));
}

void LongList::addBelow(std::vector<Row> &rows, const Group &group, std::vector<Row> things)
{
    for (Row &row : things)
        row.level = group.level + 1;
    if (isSearch() || things.size() <= LongGroup) {
        rows.insert(rows.end(), things.begin(), things.end());
        return;
    }
    if (group.byLetter && things.size() > ManyNames) {
        QStringList names;
        for (const Row &row : things)
            names.append(row.name);
        for (const Range &range : byLetter(names)) {
            const QString id = group.id + u'/' + range.title;
            const bool isShown = isOpen(id, true);
            QStringList keys;
            for (const Row &row : things) {
                if (range.names.contains(row.name))
                    keys.append(row.key);
            }
            rows.push_back({{}, range.title, {}, counted(keys), group.level + 1, id,
                            isShown ? QStringLiteral("open") : QStringLiteral("closed")});
            for (const Row &row : things) {
                if (isShown && range.names.contains(row.name)) {
                    rows.push_back(row);
                    rows.back().level = group.level + 2;
                }
            }
        }
        return;
    }
    const QString more = group.id + QStringLiteral("/more");
    const bool isWhole = isOpen(more, true);
    rows.insert(rows.end(), things.begin(), isWhole ? things.end() : things.begin() + ShortGroup);
    rows.push_back({{}, isWhole ? tr("Show fewer") : tr("Show %1 more").arg(things.size() - ShortGroup), {}, {},
                    group.level + 1, more, isWhole ? QStringLiteral("open") : QStringLiteral("closed"), true});
}

void LongList::addMedications(std::vector<Row> &rows, std::vector<const DataSet *> sets, int level)
{
    std::vector<Row> current, archived;
    std::stable_sort(sets.begin(), sets.end(),
                     [](const DataSet *a, const DataSet *b) { return a->records.size() > b->records.size(); });
    for (const DataSet *set : sets) {
        Row row{keyOf(*set), name(*set), {}, QLocale().toString(qulonglong(set->records.size()))};
        if (!set->reading.medication.plan.archived) {
            current.push_back(row);
            continue;
        }
        // When it was in use is what tells these apart.
        const QString doses = set->records.size() == 1 ? tr("1 dose") : tr("%1 doses").arg(row.count);
        const QString when = days(*set, QStringLiteral("MMM yyyy"));
        row.about = when.isEmpty() ? doses : when + QStringLiteral(" \u00b7 ") + doses;
        row.count.clear();
        archived.push_back(row);
    }
    std::stable_sort(archived.begin(), archived.end(), [](const Row &a, const Row &b) { return comesBefore(a.name, b.name); });
    addMedications(rows, current, archived, tr("most used first"), level);
}

void LongList::addMedications(std::vector<Row> &rows, const std::vector<Row> &current, const std::vector<Row> &archived,
                              const QString &order, int level)
{
    const QString byUse = current.size() > 1 ? order : QString();
    if (archived.empty() || current.empty()) {
        // One group needs no other around it.
        add(rows, {QStringLiteral("current"), tr("Medications"), byUse, level}, current);
        add(rows, {QStringLiteral("archived"), tr("Medications archived in Apple Health"), {}, level, true, true}, archived);
    } else if (isSearch()) {
        add(rows, {QStringLiteral("current"), tr("Medications"), {}, level}, current);
        add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health"), {}, level}, archived);
    } else {
        const bool opened = isOpen(QStringLiteral("medications"), false);
        QStringList keys;
        for (const std::vector<Row> *some : {&current, &archived}) {
            for (const Row &row : *some)
                keys.append(row.key);
        }
        rows.push_back({{}, tr("Medications"), {}, counted(keys), level,
                        QStringLiteral("medications"), opened ? QStringLiteral("open") : QStringLiteral("closed")});
        if (opened) {
            add(rows, {QStringLiteral("current"), tr("Current"), byUse, level + 1}, current);
            add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health"), {}, level + 1, true, true}, archived);
        } else { // they can still be ticked as a whole
            for (const Row &row : current)
                m_members[QStringLiteral("current")].append(row.key);
            for (const Row &row : archived)
                m_members[QStringLiteral("archived")].append(row.key);
        }
    }
}

void LongList::setRows(std::vector<Row> rows)
{
    // Only what differs changes, so that the list stays where it is when a group opens.
    size_t same = 0;
    while (same < rows.size() && same < m_rows.size() && rows[same] == m_rows[same])
        ++same;
    size_t end = 0;
    while (end < rows.size() - same && end < m_rows.size() - same && rows[rows.size() - 1 - end] == m_rows[m_rows.size() - 1 - end])
        ++end;
    const size_t changes = std::min(rows.size(), m_rows.size()) - same - end;
    const size_t before = m_rows.size();
    for (size_t i = same; i < same + changes; ++i)
        m_rows[i] = rows[i];
    if (changes > 0)
        emit dataChanged(index(int(same)), index(int(same + changes) - 1));
    const size_t from = same + changes;
    if (rows.size() < before) {
        beginRemoveRows({}, int(from), int(from + before - rows.size()) - 1);
        m_rows = std::move(rows);
        endRemoveRows();
    } else if (rows.size() > before) {
        beginInsertRows({}, int(from), int(from + rows.size() - before) - 1);
        m_rows = std::move(rows);
        endInsertRows();
    }
}

std::vector<LongList::Row> LongList::read()
{
    m_found = 0;
    m_members.clear();
    return makeRows();
}

void LongList::update()
{
    setRows(read());
    emit changed();
}

void LongList::refresh()
{
    update();
    emit foundChanged();
    emit readAgain();
}

void LongList::startOver()
{
    m_search.clear();
    emit searchChanged();
    m_turned.clear();
    refresh();
}

void LongList::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    emit searchChanged();
    update();
    emit foundChanged();
}

void LongList::toggle(const QString &group)
{
    if (!m_turned.remove(group))
        m_turned.insert(group);
    update();
}
