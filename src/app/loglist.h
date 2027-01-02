// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "longlist.h"

#include <QVariant>

#include <functional>

// Everything that can be logged, what was logged last first. QML calls it App.logList.
class LogList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed)
    // Whether all of it is in one group that starts closed, where there is little room.
    Q_PROPERTY(bool folds READ folds WRITE setFolds NOTIFY changed)

public:
    // `things` gives those of LogModel.
    explicit LogList(std::function<QVariantList()> things, QObject *parent = nullptr);

    int total() const { return m_total; }
    bool folds() const { return m_folds; }
    void setFolds(bool folds);

protected:
    std::vector<Row> makeRows() override;

private:
    std::function<QVariantList()> m_things;
    int m_total = 0;
    bool m_folds = false;
};
