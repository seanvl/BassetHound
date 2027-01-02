// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "picklist.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

PickList::PickList(std::function<QVariantList()> items, bool several, QObject *parent)
    : LongList(parent)
    , m_items(std::move(items))
    , m_several(several)
{
}

QStringList PickList::ticked() const
{
    QStringList keys;
    const QVariantList items = m_items();
    for (const QVariant &item : items) {
        if (const QString key = item.toMap()[QStringLiteral("key")].toString(); m_ticked.contains(key))
            keys.append(key);
    }
    return keys;
}

void PickList::setTicked(const QStringList &keys)
{
    if (keys == m_ticked)
        return;
    m_ticked = keys;
    update();
}

void PickList::setMost(int most)
{
    if (most == m_most || most < 1)
        return;
    m_most = most;
    update();
}

void PickList::tick(const QString &key)
{
    if (!m_several)
        m_ticked = {key};
    else if (!m_ticked.removeOne(key))
        m_ticked.append(key);
    update();
}

void PickList::tickAll()
{
    const bool isAll = ticked().size() == total();
    m_ticked.clear();
    const QVariantList items = isAll ? QVariantList() : m_items();
    for (const QVariant &item : items)
        m_ticked.append(item.toMap()[QStringLiteral("key")].toString());
    update();
}

void PickList::startOver()
{
    m_ticked.clear();
    LongList::startOver();
}

std::vector<LongList::Row> PickList::makeRows()
{
    std::vector<QVariantMap> items;
    const QVariantList all = m_items();
    for (const QVariant &item : all)
        items.push_back(item.toMap());
    std::stable_sort(items.begin(), items.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a[QStringLiteral("records")].toLongLong() > b[QStringLiteral("records")].toLongLong();
    });

    std::vector<Row> measures, others, current, archived, memories;
    for (const QVariantMap &item : items) {
        const QString name = item[QStringLiteral("name")].toString();
        Row row{item[QStringLiteral("key")].toString(), name.isEmpty() ? tr("(no name)") : name};
        row.count = QLocale().toString(item[QStringLiteral("records")].toLongLong());
        if (item[QStringLiteral("isMemory")].toBool()) {
            row.count = item[QStringLiteral("when")].toString();
            memories.push_back(row);
        } else if (Kind(item[QStringLiteral("kind")].toInt()) == Kind::Medication) {
            (item[QStringLiteral("archived")].toBool() ? archived : current).push_back(row);
        } else {
            (item[QStringLiteral("charted")].toBool() ? measures : others).push_back(row);
        }
    }

    const size_t most = size_t(m_most);
    const bool onlyMedications = measures.empty() && others.empty() && memories.empty();
    std::vector<Row> rows;
    add(rows, {QStringLiteral("measures"), tr("Measures"), {}, 0, false, true, most}, measures);
    add(rows, {QStringLiteral("others"), tr("Yes or no, and words"), {}, 0, false, true, most}, others);
    if (onlyMedications && !current.empty() && !archived.empty()) {
        // Nothing else is here to tell them from.
        add(rows, {QStringLiteral("current"), tr("Current"), tr("most used first"), 0, false, false, most}, current);
        add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health"), {}, 0, true, true, most}, archived);
    } else {
        addMedications(rows, current, archived, tr("most used first"), 0);
    }
    add(rows, {QStringLiteral("memories"), tr("From memory"), {}, 0, false, false, most}, memories);
    return rows;
}
