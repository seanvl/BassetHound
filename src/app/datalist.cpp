// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "datalist.h"

#include "chartlayer.h"
#include "convert.h"
#include "spans.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

DataList::DataList(std::function<const Project *()> project, const ColumnsModel &columns,
                   std::function<QVariantList()> memories, QObject *parent)
    : LongList(parent)
    , m_project(std::move(project))
    , m_columns(columns)
    , m_memories(std::move(memories))
{
    connect(&m_columns, &ColumnsModel::edited, this, &DataList::detailsChanged);
    connect(this, &DataList::pickedChanged, this, &DataList::detailsChanged);
    connect(this, &DataList::detailsChanged, this, &DataList::tickedChanged);
    connect(this, &LongList::readAgain, this, &DataList::pickedChanged);
    connect(this, &LongList::changed, this, &DataList::tickedChanged);
}

int DataList::total() const
{
    return m_project() ? int(m_project()->dataSets.size()) : 0;
}

QString DataList::counted(const QStringList &keys) const
{
    const QLocale locale;
    if (!m_isSelecting)
        return LongList::counted(keys);
    const auto ticked = std::count_if(keys.begin(), keys.end(), [this](const QString &key) { return m_ticked.contains(key); });
    return tr("%1 of %2").arg(locale.toString(qlonglong(ticked)), locale.toString(keys.size()));
}

std::vector<DataList::Row> DataList::makeRows()
{
    std::vector<Row> rows;
    const Project *project = m_project();
    if (!project)
        return rows;

    std::vector<Row> measures, others, leftOut, memories;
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
    addMedications(rows, std::move(taken));
    if (main && main->reading.kind == Kind::Medication) {
        for (Row &row : rows) {
            if (row.key == toQt(main->id))
                row.count = tr("chart opens on it");
        }
    }
    if (m_isSelecting)
        return rows; // the others have nothing to change together
    add(rows, {QStringLiteral("memories"), tr("From memory")}, memories);
    add(rows, {QStringLiteral("left"), tr("Left out"), {}, 0, true, true}, leftOut);
    return rows;
}

void DataList::startOver()
{
    m_picked.clear();
    m_isSelecting = false;
    m_ticked.clear();
    LongList::startOver();
}

void DataList::setSelecting(bool selecting)
{
    if (selecting == m_isSelecting)
        return;
    m_isSelecting = selecting;
    m_ticked.clear();
    update();
}

void DataList::tick(const QString &key)
{
    if (!m_isSelecting)
        return;
    if (!m_ticked.remove(key))
        m_ticked.insert(key);
    update();
}

void DataList::tickAll(const QString &group)
{
    const QStringList keys = m_members.value(group);
    if (!m_isSelecting || keys.isEmpty())
        return;
    const bool all = std::all_of(keys.begin(), keys.end(), [this](const QString &key) { return m_ticked.contains(key); });
    for (const QString &key : keys) {
        if (all)
            m_ticked.remove(key);
        else
            m_ticked.insert(key);
    }
    update();
}

QStringList DataList::ticked() const
{
    QStringList keys;
    if (const Project *project = m_project()) {
        for (const DataSet &set : project->dataSets) {
            if (m_ticked.contains(toQt(set.id)))
                keys.append(toQt(set.id));
        }
    }
    return keys;
}

QVariantMap DataList::tickedFacts() const
{
    constexpr qsizetype MostNames = 6;
    const QStringList keys = ticked();
    QStringList names;
    QVariantList combines;
    int doses = 0;
    int measures = 0;
    for (const QString &key : keys) {
        const int row = m_columns.rowOf(key);
        if (row < 0)
            continue;
        const auto value = [&](int role) { return m_columns.data(m_columns.index(row), role); };
        names.append(name(*m_project()->find(key.toStdString())));
        const Kind kind = Kind(value(ColumnsModel::KindRole).toInt());
        doses += kind == Kind::Medication && value(ColumnsModel::DosesRole).toMap()[QStringLiteral("count")].toInt() > 1;
        if ((kind != Kind::Mood && kind != Kind::Number) || value(ColumnsModel::WasMedicationRole).toBool())
            continue;
        const QVariantList ways = value(ColumnsModel::CombinesRole).toList();
        if (measures++ == 0)
            combines = ways;
        combines.erase(std::remove_if(combines.begin(), combines.end(),
                                      [&ways](const QVariant &way) { return !ways.contains(way); }), combines.end());
    }
    const auto more = names.size() - MostNames;
    if (more > 1)
        names = names.mid(0, MostNames) + QStringList(tr("and %1 more").arg(more));
    return {{QStringLiteral("count"), int(keys.size())},
            {QStringLiteral("names"), names.join(QStringLiteral(" \u00b7 "))},
            {QStringLiteral("doses"), doses},
            {QStringLiteral("measures"), measures},
            {QStringLiteral("combines"), combines}};
}

QVariantList DataList::wholes() const
{
    QVariantList list;
    const auto offer = [&](const QString &group, const QString &name) {
        const QStringList keys = m_members.value(group);
        if (keys.size() > 1)
            list.append(QVariantMap{{QStringLiteral("group"), group}, {QStringLiteral("name"), name},
                                    {QStringLiteral("all"), std::all_of(keys.begin(), keys.end(), [this](const QString &key) {
                                         return m_ticked.contains(key); })}});
    };
    offer(QStringLiteral("measures"), tr("All measures"));
    offer(QStringLiteral("current"), m_members.contains(QStringLiteral("archived")) ? tr("All current") : tr("All medications"));
    offer(QStringLiteral("archived"), tr("All archived"));
    return list;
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
            {QStringLiteral("canBeMain"), set->reading.canBeChosen()},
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
