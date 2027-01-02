// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "library.h"
#include "projectstore.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

// The rows of the project list: the favorites, and then folders with what is in them. While the
// user searches or filters, only the projects that match.
class ProjectList : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY viewChanged)
    Q_PROPERTY(int sort READ sort WRITE setSort NOTIFY viewChanged)
    Q_PROPERTY(int openedFilter READ openedFilter WRITE setOpenedFilter NOTIFY viewChanged)
    Q_PROPERTY(int createdFilter READ createdFilter WRITE setCreatedFilter NOTIFY viewChanged)
    Q_PROPERTY(bool narrowed READ isNarrowed NOTIFY viewChanged)
    // How many projects match, and how many there are.
    Q_PROPERTY(int matching READ matching NOTIFY rowsChanged)
    Q_PROPERTY(int total READ total NOTIFY rowsChanged)
    Q_PROPERTY(int folderCount READ folderCount NOTIFY rowsChanged)

public:
    enum Role { IdRole = Qt::UserRole, NameRole, FolderRole, DepthRole, OpenRole, CountRole,
                HoldsRole, DescriptionRole, FavoriteRole, PathRole, OpenedRole, CreatedRole,
                HeadingRole, // over projects that are in no folder, and it opens and closes like one
                DateRole, // the one that the list is sorted by
                StarredRole }; // how many of those in a folder are with the favorites instead
    enum Sort { ByOpened, ByCreated, ByName };
    enum Filter { AnyTime, Week, Month, Year, Older };

    // Both have to outlive the list.
    ProjectList(ProjectStore &store, const QList<basset::Project> &projects,
                QObject *parent = nullptr);
    // Reads how the projects are arranged. Returns what the user has to know, if
    // anything.
    QString load();
    // The projects have changed.
    void refresh();

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    int sort() const { return m_sort; }
    void setSort(int sort);
    int openedFilter() const { return m_openedFilter; }
    void setOpenedFilter(int filter);
    int createdFilter() const { return m_createdFilter; }
    void setCreatedFilter(int filter);
    bool isNarrowed() const;
    int matching() const { return m_matching; }
    int total() const { return int(m_projects.size()); }
    int folderCount() const { return int(m_library.folders.size()); }

    // Shows every project again.
    Q_INVOKABLE void clear();
    // Shows or hides what is in a folder, or under a heading.
    Q_INVOKABLE void setOpen(const QString &folder, bool open);
    // These return what is wrong, if anything is. No folder means the top.
    Q_INVOKABLE QString createFolder(const QString &name, const QString &in);
    Q_INVOKABLE QString editFolder(const QString &id, const QString &name, const QString &in);
    QString deleteFolder(const QString &id);
    Q_INVOKABLE QString moveProject(const QString &id, const QString &to);
    QString setFavorite(const QString &project, bool favorite);
    // Everywhere that a project or folder can go: id, path, and whether it is
    // there now. Leave out the id for something new.
    Q_INVOKABLE QVariantList places(const QString &id = {}) const;

    // Notes that a project was opened just now.
    void opened(const QString &project);
    // Puts a new project in a folder, and shows it there. Returns what went wrong.
    QString place(const QString &project, const QString &folder);
    // What the user chose for the whole app is kept in the same place.
    const basset::Library &library() const { return m_library; }
    QString setLibrary(const basset::Library &library) { return keep(library); }

signals:
    void viewChanged();
    void rowsChanged();

private:
    struct Row
    {
        QString id;
        QString name;
        bool isFolder = false;
        int depth = 0;
        bool open = false;
        int count = 0; // of the projects anywhere in a folder
        int starred = 0; // of those, the favorites
        bool isHeading = false;
        QString holds;
        QString description;
        bool favorite = false;
        QString path; // the folders it is in, while the list is narrowed
        QString openedText;
        QString createdText;
        QDateTime opened;
        QDateTime created;
    };

    QList<Row> projectRows() const;
    bool matches(const Row &row) const;
    void show(const QList<Row> &rows);
    QString pathOf(const std::string &folder) const;
    QString folderNameProblem(const QString &name, const std::string &in, const std::string &self) const;
    QString keep(const basset::Library &library);

    ProjectStore &m_store;
    const QList<basset::Project> &m_projects;
    basset::Library m_library;
    QList<Row> m_rows;
    QString m_search;
    int m_sort = ByOpened;
    int m_openedFilter = AnyTime;
    int m_createdFilter = AnyTime;
    QSet<QString> m_closed; // headings
    int m_matching = 0;
};
