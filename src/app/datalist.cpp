// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "datalist.h"

#include "chartlayer.h"
#include "convert.h"
#include "spans.h"

#include <QCollator>
#include <QLocale>

#include <algorithm>

using namespace basset;

namespace {
constexpr size_t LongGroup = 8; // a longer one is cut short
constexpr size_t ShortGroup = 5; // to this
constexpr size_t ManyNames = 20; // more than this are split by their first letter

QString name(const DataSet &set)
{
    const QString name = toQt(set.reading.name);
    return name.isEmpty() ? DataList::tr("(no name)") : name;
}

QString entries(const DataSet &set)
{
    return set.records.size() == 1 ? DataList::tr("1 entry")
                                   : DataList::tr("%1 entries").arg(QLocale().toString(qulonglong(set.records.size())));
}

// The first and last day as `format` says, or one of them if they look the same.
QString days(const DataSet &set, const QString &format)
{
    if (set.records.empty())
        return {};
    const QLocale locale;
    const QString first = locale.toString(toQt(set.records.front().when.day), format);
    const QString last = locale.toString(toQt(set.records.back().when.day), format);
    return first == last ? first : DataList::tr("%1 to %2").arg(first, last);
}

bool comesBefore(const QString &a, const QString &b)
{
    static const QCollator collator = [] {
        QCollator one;
        one.setNumericMode(true);
        one.setCaseSensitivity(Qt::CaseInsensitive);
        return one;
    }();
    return collator.compare(a, b) < 0;
}
}

bool DataList::Row::operator==(const Row &other) const
{
    return key == other.key && name == other.name && about == other.about && count == other.count
        && level == other.level && group == other.group && fold == other.fold && isMore == other.isMore
        && isMemory == other.isMemory;
}

DataList::DataList(std::function<const Project *()> project, const ColumnsModel &columns,
                   std::function<QVariantList()> memories, QObject *parent)
    : QAbstractListModel(parent)
    , m_project(std::move(project))
    , m_columns(columns)
    , m_memories(std::move(memories))
{
    connect(&m_columns, &ColumnsModel::edited, this, &DataList::detailsChanged);
    connect(this, &DataList::pickedChanged, this, &DataList::detailsChanged);
}

int DataList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QHash<int, QByteArray> DataList::roleNames() const
{
    return {{KeyRole, "key"}, {NameRole, "name"}, {AboutRole, "about"}, {CountRole, "count"}, {LevelRole, "level"},
            {GroupRole, "group"}, {FoldRole, "fold"}, {MoreRole, "isMore"}, {MemoryRole, "isMemory"}};
}

QVariant DataList::data(const QModelIndex &index, int role) const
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
    }
    return {};
}

int DataList::total() const
{
    return m_project() ? int(m_project()->dataSets.size()) : 0;
}

QList<DataList::Range> DataList::byLetter(QStringList names)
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

bool DataList::isOpen(const QString &group, bool startsClosed) const
{
    return m_turned.contains(group) == startsClosed;
}

void DataList::add(std::vector<Row> &rows, const Group &group, std::vector<Row> things)
{
    const bool isSearch = !m_search.simplified().isEmpty();
    if (isSearch) {
        things.erase(std::remove_if(things.begin(), things.end(), [this](const Row &row) {
            return !row.name.contains(m_search.simplified(), Qt::CaseInsensitive);
        }), things.end());
    }
    m_found += int(things.size());
    if (things.empty())
        return;
    const bool opened = isSearch || isOpen(group.id, group.startsClosed);
    const QString count = QLocale().toString(qulonglong(things.size()));
    Row heading{{}, group.name, {}, group.count.isEmpty() ? count : tr("%1, %2").arg(count, group.count), group.level,
                group.id, {}};
    if (!isSearch)
        heading.fold = opened ? QStringLiteral("open") : QStringLiteral("closed");
    rows.push_back(std::move(heading));
    if (!opened)
        return;
    for (Row &row : things)
        row.level = group.level + 1;
    if (isSearch || things.size() <= LongGroup) {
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
            rows.push_back({{}, range.title, {}, QLocale().toString(range.names.size()), group.level + 1, id,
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

std::vector<DataList::Row> DataList::makeRows()
{
    m_found = 0;
    std::vector<Row> rows;
    const Project *project = m_project();
    if (!project)
        return rows;

    std::vector<Row> measures, others, current, archived, leftOut, memories;
    std::vector<const DataSet *> taken;
    const DataSet *main = project->mainMeasure();
    for (const DataSet &set : project->dataSets) {
        const Row row{toQt(set.id), name(set), {}, &set == main ? tr("chart opens on it") : entries(set)};
        if (set.reading.kind == Kind::LeaveOut)
            leftOut.push_back(row);
        else if (set.reading.kind == Kind::Medication)
            taken.push_back(&set);
        else if (set.reading.canBeCharted() || &set == main)
            measures.push_back(row);
        else
            others.push_back(row);
    }
    std::stable_partition(measures.begin(), measures.end(), [&](const Row &row) { return main && row.key == toQt(main->id); });
    std::stable_sort(taken.begin(), taken.end(),
                     [](const DataSet *a, const DataSet *b) { return a->records.size() > b->records.size(); });
    for (const DataSet *set : taken) {
        Row row{toQt(set->id), name(*set), {}, QLocale().toString(qulonglong(set->records.size()))};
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
    for (const QVariant &item : m_memories()) {
        const QVariantMap memory = item.toMap();
        Row row{memory[QStringLiteral("key")].toString(), memory[QStringLiteral("text")].toString(),
                memory[QStringLiteral("dates")].toString(), {}};
        if (!memory[QStringLiteral("shown")].toBool())
            row.about += QStringLiteral(" \u00b7 ") + tr("Hidden from the chart");
        row.isMemory = true;
        memories.push_back(row);
    }

    add(rows, {QStringLiteral("measures"), tr("Measures"), {}, 0, false, true}, measures);
    add(rows, {QStringLiteral("others"), tr("Yes or no, and words"), {}, 0, false, true}, others);
    const QString byUse = current.size() > 1 ? tr("most used first") : QString();
    if (archived.empty() || current.empty()) {
        // One group needs no other around it.
        add(rows, {QStringLiteral("current"), tr("Medications"), byUse}, current);
        add(rows, {QStringLiteral("archived"), tr("Medications archived in Apple Health"), {}, 0, true, true}, archived);
    } else if (!m_search.simplified().isEmpty()) {
        add(rows, {QStringLiteral("current"), tr("Medications")}, current);
        add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health")}, archived);
    } else {
        const bool opened = isOpen(QStringLiteral("medications"), false);
        rows.push_back({{}, tr("Medications"), {}, QLocale().toString(qulonglong(taken.size())), 0,
                        QStringLiteral("medications"), opened ? QStringLiteral("open") : QStringLiteral("closed")});
        if (opened) {
            add(rows, {QStringLiteral("current"), tr("Current"), byUse, 1}, current);
            add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health"), {}, 1, true, true}, archived);
        }
    }
    add(rows, {QStringLiteral("memories"), tr("From memory")}, memories);
    add(rows, {QStringLiteral("left"), tr("Left out"), {}, 0, true, true}, leftOut);
    return rows;
}

void DataList::setRows(std::vector<Row> rows)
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

void DataList::refresh()
{
    setRows(makeRows());
    emit changed();
    emit pickedChanged();
}

void DataList::startOver()
{
    m_search.clear();
    m_picked.clear();
    m_turned.clear();
    refresh();
}

void DataList::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    setRows(makeRows());
    emit changed();
    emit foundChanged();
}

void DataList::toggle(const QString &group)
{
    if (!m_turned.remove(group))
        m_turned.insert(group);
    setRows(makeRows());
    emit changed();
}

bool DataList::hasPicked() const
{
    return !m_picked.isEmpty() && m_project() && m_project()->find(m_picked.toStdString());
}

QString DataList::picked() const
{
    const Project *project = m_project();
    if (!project || project->dataSets.empty())
        return {};
    if (hasPicked())
        return m_picked;
    const DataSet *main = project->mainMeasure();
    return toQt(main ? main->id : project->dataSets.front().id);
}

void DataList::pick(const QString &key)
{
    if (key == m_picked)
        return;
    m_picked = key;
    emit pickedChanged();
}

QVariantMap DataList::details() const
{
    const Project *project = m_project();
    const DataSet *set = project ? project->find(picked().toStdString()) : nullptr;
    if (!set)
        return {};
    const QString when = days(*set, QStringLiteral("MMM d, yyyy"));
    const DataSet *main = project->mainMeasure();
    return {{QStringLiteral("row"), m_columns.rowOf(toQt(set->id))},
            {QStringLiteral("about"), when.isEmpty() ? entries(*set) : tr("%1, %2").arg(entries(*set), when)},
            {QStringLiteral("layer"), toQt(itemKey(set->id))},
            {QStringLiteral("isMain"), set == main},
            {QStringLiteral("canBeMain"), set->reading.canBeMain()},
            {QStringLiteral("canShow"), project->canShow(set->id)},
            {QStringLiteral("on"), project->shows(set->id)},
            {QStringLiteral("archived"), set->reading.kind == Kind::Medication && set->reading.medication.plan.archived},
            {QStringLiteral("isHealth"), set->source == "Apple Health"}};
}

QVariantMap DataList::column() const
{
    QVariantMap values;
    const int row = m_columns.rowOf(picked());
    if (row < 0)
        return values;
    const auto names = m_columns.roleNames();
    for (auto it = names.begin(); it != names.end(); ++it)
        values.insert(QString::fromLatin1(it.value()), m_columns.data(m_columns.index(row), it.key()));
    return values;
}
