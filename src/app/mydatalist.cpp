// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "mydatalist.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

MyDataList::MyDataList(std::function<QVariantList()> items, QObject *parent)
    : LongList(parent)
    , m_items(std::move(items))
{
    connect(this, &LongList::readAgain, this, &MyDataList::pickedChanged);
}

void MyDataList::setOrder(const QString &order)
{
    if (order == m_order)
        return;
    m_order = order;
    update();
}

void MyDataList::pick(const QString &key)
{
    if (key == m_picked)
        return;
    m_picked = key;
    emit pickedChanged();
}

QVariantMap MyDataList::details() const
{
    if (m_picked.isEmpty())
        return {};
    for (const QVariant &item : m_items()) {
        if (const QVariantMap one = item.toMap(); one[QStringLiteral("key")] == m_picked)
            return one;
    }
    return {};
}

void MyDataList::startOver()
{
    m_picked.clear();
    LongList::startOver();
}

std::vector<LongList::Row> MyDataList::makeRows()
{
    std::vector<QVariantMap> items;
    for (const QVariant &item : m_items())
        items.push_back(item.toMap());
    std::stable_sort(items.begin(), items.end(), [this](const QVariantMap &a, const QVariantMap &b) {
        const QString number = m_order == QStringLiteral("latest") ? QStringLiteral("last") : QStringLiteral("records");
        const qlonglong one = a[number].toLongLong();
        const qlonglong other = b[number].toLongLong();
        if (m_order != QStringLiteral("name") && one != other)
            return one > other;
        return comesBefore(a[QStringLiteral("name")].toString(), b[QStringLiteral("name")].toString());
    });

    std::vector<Row> measures, others, current, archived, memories, deleted;
    for (const QVariantMap &item : items) {
        const QString name = item[QStringLiteral("name")].toString();
        const QString when = item[QStringLiteral("when")].toString();
        const QString used = item[QStringLiteral("usedIn")].toString();
        const bool isMemory = item[QStringLiteral("isMemory")].toBool();
        const qlonglong records = item[QStringLiteral("records")].toLongLong();
        const QString count = QLocale().toString(records);
        const QString from = item[QStringLiteral("from")].toString();
        Row row{item[QStringLiteral("key")].toString(), name.isEmpty() ? tr("(no name)") : name};
        row.cells = {isMemory ? tr("From memory") : from, isMemory ? QString() : count, when, used.isEmpty() ? tr("No project") : used};
        QStringList about{isMemory ? when : records == 1 ? tr("1 entry") : tr("%1 entries").arg(count)};
        if (!isMemory)
            about.append(from);
        about.removeAll(QString());
        if (used.isEmpty())
            about.append(tr("in no project"));
        row.about = about.join(QStringLiteral(" \u00b7 "));
        const Kind kind = Kind(item[QStringLiteral("kind")].toInt());
        if (isMemory)
            (item[QStringLiteral("deleted")].toBool() ? deleted : memories).push_back(row);
        else if (kind == Kind::Medication)
            (item[QStringLiteral("archived")].toBool() ? archived : current).push_back(row);
        else
            (item[QStringLiteral("charted")].toBool() ? measures : others).push_back(row);
    }

    std::vector<Row> rows;
    add(rows, {QStringLiteral("measures"), tr("Measures"), {}, 0, false, true}, measures);
    add(rows, {QStringLiteral("others"), tr("Yes or no, and words"), {}, 0, false, true}, others);
    addMedications(rows, current, archived, m_order == QStringLiteral("entries") ? tr("most entries first")
                   : m_order == QStringLiteral("latest") ? tr("latest first") : QString(), 0);
    add(rows, {QStringLiteral("memories"), tr("From memory")}, memories);
    add(rows, {QStringLiteral("deleted"), tr("Deleted, can come back"), {}, 0, true}, deleted);
    return rows;
}
