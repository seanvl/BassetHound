// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "loglist.h"

#include <algorithm>

LogList::LogList(std::function<QVariantList()> things, QObject *parent)
    : LongList(parent)
    , m_things(std::move(things))
{
}

void LogList::setFolds(bool folds)
{
    if (folds == m_folds)
        return;
    m_folds = folds;
    update();
}

std::vector<LongList::Row> LogList::makeRows()
{
    std::vector<QVariantMap> things;
    for (const QVariant &thing : m_things())
        things.push_back(thing.toMap());
    m_total = int(things.size());
    std::stable_sort(things.begin(), things.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a[QStringLiteral("at")].toLongLong() > b[QStringLiteral("at")].toLongLong();
    });
    std::vector<Row> used, archived;
    for (const QVariantMap &thing : things) {
        const Row row{thing[QStringLiteral("key")].toString(), thing[QStringLiteral("name")].toString(), {},
                      thing[QStringLiteral("day")].toString()};
        (thing[QStringLiteral("archived")].toBool() ? archived : used).push_back(row);
    }

    std::vector<Row> rows;
    Group all{QStringLiteral("all"), tr("Everything you track"), {}, 0, true};
    all.most = 10;
    const bool isInside = m_folds && !isSearch(); // the archived ones are in that group too
    if (m_folds || isSearch()) {
        add(rows, all, used);
    } else {
        all.level = -1; // the heading is on the screen already
        addBelow(rows, all, used);
    }
    if (!isInside || isOpen(all.id, true))
        add(rows, {QStringLiteral("archived"), tr("Archived in Apple Health"), {}, isInside ? 1 : 0, true, true}, archived);
    return rows;
}
