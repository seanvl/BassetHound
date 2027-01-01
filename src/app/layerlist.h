// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"

#include <QAbstractListModel>
#include <QSet>
#include <QtQml/qqmlregistration.h>

#include <functional>

// Everything that can go on the chart with the main measure, grouped by the file it
// came from. It serves two places: the screen that asks what to show after an import,
// where rows are ticked, and the list on the chart, where they are switched on and off.
// It never changes a project itself. QML calls it App.layerList.
class LayerList : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    // How many things the chart holds. It depends on the size of the window.
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY changed)
    // How many are ticked, or on the chart, and how many are not.
    Q_PROPERTY(int onCount READ onCount NOTIFY changed)
    Q_PROPERTY(int offCount READ offCount NOTIFY changed)
    Q_PROPERTY(int found READ rows NOTIFY changed) // how many rows there are
    // What the import brought, for the screen that asks.
    Q_PROPERTY(QString newText READ newText NOTIFY changed)
    // Why the last tap did something else than it says, or nothing.
    Q_PROPERTY(QString message READ message NOTIFY changed)
    // The one that the answer should start with, or nothing.
    Q_PROPERTY(QString featured READ featured NOTIFY changed)

public:
    enum Role {
        KeyRole = Qt::UserRole + 1,
        NameRole,
        HintRole,
        NewRole, // came with the last import
        OnRole,
        LookedUpRole, // daylight or weather, which need a city
        WeatherRole,
        ShapeRole, // a few values from 0 to 1, for a tiny line
        HeadingRole, // the name of the group, on its first row
        CountRole, // what the group holds, in words
        HiddenRole, // on the last row of a group that is cut short: how many there are
        GroupRole,
        FoldRole, // on a heading that the user can open and close: "open" or "closed"
        HeadingOnlyRole, // no thing of its own, only a heading
    };

    // `project` gives the open project, or null.
    explicit LayerList(std::function<const basset::Project *()> project, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    int limit() const { return m_limit; }
    void setLimit(int limit);
    int onCount() const;
    int offCount() const;
    int rows() const { return int(m_rows.size()); }
    QString newText() const;
    QString message() const { return m_message; }
    void setMessage(const QString &message);
    QString featured() const { return m_featured; }

    // Shows the whole of a group that is cut short or closed.
    Q_INVOKABLE void showAll(const QString &group);
    Q_INVOKABLE void close(const QString &group);
    // Ticks or unticks a row on the screen that asks.
    Q_INVOKABLE void tick(const QString &key);

    // After an import: marks these data sets as new. Returns whether there is something
    // to ask, and starts asking if so.
    bool ask(const QString &file, const std::vector<std::string> &dataSets, const QString &wanted = {});
    // Whether everything that is new is ticked, so that there is nothing to choose.
    bool allTicked() const;
    bool isAsking() const { return m_asking; }
    // The project's layers with what was ticked, and without what was unticked.
    std::vector<basset::ChartItem> chosen() const;
    void stopAsking();
    // Forgets what is new, for another project.
    void clear();
    // Reads the project again.
    void refresh();

signals:
    void changed();

private:
    struct Row
    {
        basset::ChartItem item;
        QString heading;
        QString count;
        QString group;
        int hidden = 0;
        QString fold = {};
        bool headingOnly = false;
        bool operator==(const Row &other) const;
    };

    bool isOn(const basset::ChartItem &item) const;
    bool isNew(const basset::ChartItem &item) const;
    std::vector<basset::ChartItem> all() const; // that can be shown
    std::vector<Row> makeRows() const;
    // A heading for each group of names that start alike, and below it those that are on, or all
    // of them if the group is open.
    void addFolded(std::vector<Row> &rows, const std::vector<basset::ChartItem> &members,
                   const std::vector<std::string> &starts, const QString &file) const;
    QString hint(const basset::ChartItem &item) const;
    QVariantList shape(const basset::ChartItem &item) const;

    std::function<const basset::Project *()> m_project;
    std::vector<Row> m_rows;
    QString m_search;
    int m_limit = 5;
    QSet<QString> m_whole; // groups that are not cut short
    std::vector<std::string> m_new; // ids of data sets
    QString m_file;
    bool m_asking = false;
    std::vector<basset::ChartItem> m_ticked;
    QString m_message;
    QString m_featured;
};
