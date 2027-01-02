// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "longlist.h"

#include <QVariant>

#include <functional>

// Everything in My data, whatever project uses it, one row each. One of them can be picked, to
// see all about it. QML calls it App.myDataList.
class MyDataList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed)
    // What comes first in each group: "entries" for the most entries, "name", or "latest".
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY changed)
    Q_PROPERTY(QString picked READ picked WRITE pick NOTIFY pickedChanged)
    // What MyDataModel knows about the one that is picked. Empty once it is gone.
    Q_PROPERTY(QVariantMap details READ details NOTIFY pickedChanged)

public:
    // `items` gives those of MyDataModel.
    explicit MyDataList(std::function<QVariantList()> items, QObject *parent = nullptr);

    int total() const { return int(m_items().size()); }
    QString order() const { return m_order; }
    void setOrder(const QString &order);
    QString picked() const { return m_picked; }
    void pick(const QString &key);
    QVariantMap details() const;

    void startOver() override;

signals:
    void pickedChanged();

protected:
    std::vector<Row> makeRows() override;

private:
    std::function<QVariantList()> m_items;
    QString m_order = QStringLiteral("entries");
    QString m_picked;
};
