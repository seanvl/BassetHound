// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once

#include "longlist.h"

#include <QVariantMap>

#include <functional>

// A list to choose from, when there are too many for a button each: one of them, or as many as
// the user wants.
class PickList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(QStringList ticked READ ticked NOTIFY changed)
    Q_PROPERTY(int most READ most WRITE setMost NOTIFY changed) // in sight of a long group

public:
    // `items` gives what there is, each with key, name and records, what MyDataModel says about
    // its kind, charted and archived, and isMemory.
    PickList(std::function<QVariantList()> items, bool several, QObject *parent = nullptr);

    int total() const { return int(m_items().size()); }
    QStringList ticked() const; // those that are still there
    void setTicked(const QStringList &keys);
    int most() const { return m_most; }
    void setMost(int most);

    Q_INVOKABLE void tick(const QString &key); // or takes the tick away, with several
    Q_INVOKABLE void tickAll(); // or none, if all of them are

    void startOver() override; // without a tick

protected:
    std::vector<Row> makeRows() override;
    bool isTicked(const QString &key) const override { return m_ticked.contains(key); }

private:
    std::function<QVariantList()> m_items;
    bool m_several;
    QStringList m_ticked;
    int m_most = 8;
};
