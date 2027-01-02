// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "chartlist.h"

#include "chartlayer.h"
#include "convert.h"

#include <algorithm>

using namespace basset;

ChartList::ChartList(std::function<const Project *()> project, std::function<int()> limit,
                     std::function<bool(const ChartItem &)> isNew, QObject *parent)
    : LongList(parent)
    , m_project(std::move(project))
    , m_limit(std::move(limit))
    , m_isNew(std::move(isNew))
{
}

std::vector<ChartItem> ChartList::all() const
{
    std::vector<ChartItem> items;
    const Project *project = m_project();
    if (!project)
        return items;
    for (const DataSet &set : project->dataSets) {
        if (project->canShow(set.id) || project->canBringBack(set.id))
            items.emplace_back(set.id);
    }
    items.insert(items.end(), std::begin(AllLayers), std::end(AllLayers));
    return items;
}

LongList::Row ChartList::row(const ChartItem &item) const
{
    const Project &project = *m_project();
    const auto *id = std::get_if<std::string>(&item);
    QString count = id ? entries(*project.find(*id)) : QString();
    // After a first import everything is new, and that says nothing.
    const bool allNew = std::all_of(project.dataSets.begin(), project.dataSets.end(),
                                    [this](const DataSet &set) { return m_isNew(set.id); });
    if (!allNew && m_isNew(item))
        count = tr("new, %1").arg(count);
    return {toQt(itemKey(item)), ChartLayer::nameOf(project, item), {}, count};
}

QString ChartList::keyOf(const DataSet &set) const
{
    return toQt(itemKey(set.id));
}

bool ChartList::isTicked(const QString &key) const
{
    const auto item = itemFromKey(key.toStdString());
    return item && m_project() && m_project()->canShow(*item) && m_project()->shows(*item);
}

QVariantMap ChartList::facts(const QString &key) const
{
    const auto item = itemFromKey(key.toStdString());
    return {{QStringLiteral("key"), key},
            {QStringLiteral("on"), isTicked(key)},
            {QStringLiteral("lookedUp"), item && std::holds_alternative<Layer>(*item)},
            {QStringLiteral("weather"), item && isWeather(*item)}};
}

std::vector<LongList::Row> ChartList::makeRows()
{
    std::vector<Row> rows;
    const Project *project = m_project();
    if (!project)
        return rows;

    std::vector<Row> on, off, others, lookedUp, leftOut; // `off` is all but those that are on
    std::vector<const DataSet *> taken;
    for (const ChartItem &item : project->shownLayers())
        on.push_back(row(item)); // as they are on the chart
    for (const ChartItem &item : all()) {
        const auto *id = std::get_if<std::string>(&item);
        const DataSet *set = id ? project->find(*id) : nullptr;
        if (project->canShow(item) && project->shows(item))
            continue;
        off.push_back(row(item));
        if (!set)
            lookedUp.push_back(off.back());
        else if (!project->canShow(item))
            leftOut.push_back(off.back());
        else if (set->reading.kind == Kind::Medication)
            taken.push_back(set);
        else
            others.push_back(off.back());
    }
    std::stable_partition(others.begin(), others.end(), [this](const Row &row) {
        const auto item = itemFromKey(row.key.toStdString());
        return item && m_isNew(*item);
    });
    add(rows, {QStringLiteral("on"), tr("On the chart"), tr("at most %1").arg(m_limit())}, on);
    if (isSearch()) {
        add(rows, {QStringLiteral("off"), tr("Not on the chart")}, off);
        return rows;
    }
    if (off.empty())
        return rows;
    const bool opened = isOpen(QStringLiteral("off"), false);
    rows.push_back({{}, tr("Not on the chart"), {}, LongList::counted(QStringList(qsizetype(off.size()), QString())), 0,
                    QStringLiteral("off"), opened ? QStringLiteral("open") : QStringLiteral("closed")});
    if (!opened)
        return rows;
    addBelow(rows, {QStringLiteral("others"), {}, {}, 0, false, true}, others);
    addMedications(rows, std::move(taken), 1);
    add(rows, {QStringLiteral("lookedUp"), tr("Weather and daylight"), {}, 1, true}, lookedUp);
    add(rows, {QStringLiteral("left"), tr("Left out before"), {}, 1, true, true}, leftOut);
    return rows;
}
