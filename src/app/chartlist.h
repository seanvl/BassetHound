// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "longlist.h"

#include <functional>

// Everything that can go on the chart with the main measure: what is on it, and below that
// what is not. It never changes a project itself. QML calls it App.chartList.
class ChartList : public LongList
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(int total READ total NOTIFY changed)

public:
    // `project` gives the open project, or null. `limit` is how many the chart holds, and
    // `isNew` tells what came with the last import.
    ChartList(std::function<const basset::Project *()> project, std::function<int()> limit,
              std::function<bool(const basset::ChartItem &)> isNew, QObject *parent = nullptr);

    int total() const { return int(all().size()); }
    // What is needed to switch it on or off: key, on, lookedUp and weather.
    Q_INVOKABLE QVariantMap facts(const QString &key) const;

protected:
    std::vector<Row> makeRows() override;
    QString keyOf(const basset::DataSet &set) const override;
    bool isTicked(const QString &key) const override;

private:
    std::vector<basset::ChartItem> all() const;
    Row row(const basset::ChartItem &item) const;

    std::function<const basset::Project *()> m_project;
    std::function<int()> m_limit;
    std::function<bool(const basset::ChartItem &)> m_isNew;
};
