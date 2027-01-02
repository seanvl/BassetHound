// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "projectlist.h"

#include "convert.h"

#include <QLocale>
#include <QUuid>

#include <algorithm>
#include <functional>
#include <map>

using namespace basset;

// The ids of the headings. Those of folders and projects never have a star.
static const QString Favorites = QStringLiteral("*favorites");
static const QString Others = QStringLiteral("*others");

// In the order of Sort. These words are part of the saved file.
static constexpr const char *SortWords[] = {"opened", "created", "name"};

static QDateTime readTime(const std::string &text)
{
    return QDateTime::fromString(toQt(text), Qt::ISODate).toLocalTime();
}

static QString dateWords(const QDateTime &time)
{
    if (!time.isValid())
        return {};
    const qint64 ago = time.date().daysTo(QDate::currentDate());
    if (ago == 0)
        return ProjectList::tr("today");
    if (ago == 1)
        return ProjectList::tr("yesterday");
    // Within the past eleven months, the month alone says which year it was.
    return QLocale().toString(time.date(), ago > 0 && ago < 330 ? QStringLiteral("MMM d")
                                                                                          : QStringLiteral("MMM d, yyyy"));
}

// So that "cafe" finds "Café".
static QString searchable(const QString &text)
{
    QString plain;
    for (const QChar letter : text.normalized(QString::NormalizationForm_KD)) {
        if (!letter.isMark())
            plain += letter;
    }
    return plain.toCaseFolded();
}

static bool isWithinPeriod(const QDateTime &time, int filter)
{
    if (filter == ProjectList::AnyTime)
        return true;
    if (!time.isValid())
        return false;
    const qint64 ago = time.date().daysTo(QDate::currentDate());
    switch (filter) {
    case ProjectList::Week:
        return ago < 7;
    case ProjectList::Month:
        return ago < 30;
    case ProjectList::Year:
        return ago < 365;
    default:
        return ago >= 365;
    }
}

static bool nameBefore(const QString &a, const QString &b)
{
    // Some systems would otherwise put every capital letter first.
    return QString::localeAwareCompare(a.toCaseFolded(), b.toCaseFolded()) < 0;
}

ProjectList::ProjectList(ProjectStore &store, const QList<Project> &projects, QObject *parent)
    : QAbstractListModel(parent)
    , m_store(store)
    , m_projects(projects)
{
}

QString ProjectList::load()
{
    QString problem;
    m_library = m_store.loadLibrary(&problem);
    for (int i = 0; i <= ByName; ++i) {
        if (m_library.sort == SortWords[i])
            m_sort = i;
    }
    refresh();
    emit viewChanged();
    return problem;
}

int ProjectList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QHash<int, QByteArray> ProjectList::roleNames() const
{
    return {{IdRole, "itemId"}, {NameRole, "name"}, {FolderRole, "isFolder"}, {DepthRole, "depth"},
            {OpenRole, "open"}, {CountRole, "count"}, {HoldsRole, "holds"},
            {DescriptionRole, "description"}, {FavoriteRole, "favorite"}, {PathRole, "path"},
            {OpenedRole, "opened"}, {CreatedRole, "created"}, {HeadingRole, "isHeading"}, {DateRole, "date"},
            {StarredRole, "starred"}};
}

QVariant ProjectList::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Row &row = m_rows[index.row()];
    switch (role) {
    case IdRole:
        return row.id;
    case NameRole:
        return row.name;
    case FolderRole:
        return row.isFolder;
    case DepthRole:
        return row.depth;
    case OpenRole:
        return row.open;
    case CountRole:
        return row.count;
    case HoldsRole:
        return row.holds;
    case DescriptionRole:
        return row.description;
    case FavoriteRole:
        return row.favorite;
    case PathRole:
        return row.path;
    case OpenedRole:
        return row.openedText;
    case CreatedRole:
        return row.createdText;
    case HeadingRole:
        return row.isHeading;
    case DateRole:
        return m_sort == ByCreated || row.openedText.isEmpty() ? row.createdText : row.openedText;
    case StarredRole:
        return row.starred;
    }
    return {};
}

// Every project, in the order the user chose.
QList<ProjectList::Row> ProjectList::projectRows() const
{
    QList<Row> rows;
    for (const Project &project : m_projects) {
        Row row;
        row.id = toQt(project.id);
        row.name = toQt(project.name);
        QStringList names;
        for (const DataSet &set : project.dataSets)
            names.append(toQt(set.reading.name));
        row.holds = names.join(QStringLiteral(", "));
        row.description = toQt(project.description);
        row.created = readTime(project.created);
        row.createdText = dateWords(row.created);
        const auto entry = m_library.projects.find(project.id);
        if (entry != m_library.projects.end()) {
            row.opened = readTime(entry->second.opened);
            row.favorite = entry->second.favorite;
            row.openedText = dateWords(row.opened);
        }
        rows.append(row);
    }
    std::stable_sort(rows.begin(), rows.end(), [this](const Row &a, const Row &b) {
        if (m_sort != ByName) {
            // A project from before the app noted this counts as opened when it was made.
            const bool opened = m_sort == ByOpened;
            const QDateTime first = opened && a.opened.isValid() ? a.opened : a.created;
            const QDateTime second = opened && b.opened.isValid() ? b.opened : b.created;
            if (first != second)
                return first > second;
        }
        return nameBefore(a.name, b.name);
    });
    return rows;
}

QString ProjectList::pathOf(const std::string &folder) const
{
    QStringList names;
    for (const Folder *at = m_library.find(folder); at; at = m_library.find(at->parent))
        names.prepend(toQt(at->name));
    return names.join(QStringLiteral(" \u203a "));
}

bool ProjectList::isNarrowed() const
{
    return !m_search.trimmed().isEmpty() || m_openedFilter != AnyTime || m_createdFilter != AnyTime;
}

bool ProjectList::matches(const Row &row) const
{
    if (!isWithinPeriod(row.opened, m_openedFilter) || !isWithinPeriod(row.created, m_createdFilter))
        return false;
    const QString text = searchable(row.name + u'\n' + row.path + u'\n' + row.holds + u'\n' + row.description);
    const QStringList words = searchable(m_search).split(u' ', Qt::SkipEmptyParts);
    return std::all_of(words.cbegin(), words.cend(), [&](const QString &word) { return text.contains(word); });
}

void ProjectList::refresh()
{
    const auto folderOf = [this](const Row &row) {
        const auto entry = m_library.projects.find(row.id.toStdString());
        return entry == m_library.projects.end() ? std::string() : entry->second.folder;
    };
    QList<Row> projects = projectRows();
    QList<Row> rows;
    if (isNarrowed()) {
        for (Row &row : projects) {
            row.path = pathOf(folderOf(row));
            if (matches(row))
                rows.append(row);
        }
        m_matching = int(rows.size());
        return show(rows);
    }

    std::map<std::string, QList<Row>> projectsIn;
    for (const Row &row : projects)
        projectsIn[folderOf(row)].append(row);
    std::map<std::string, QList<const Folder *>> foldersIn;
    for (const Folder &folder : m_library.folders)
        foldersIn[folder.parent].append(&folder);
    const auto addHeading = [&](const QString &id, const QString &name, const QList<Row> &below) {
        if (below.isEmpty())
            return;
        Row row;
        row.id = id;
        row.name = name;
        row.isHeading = true;
        row.open = !m_closed.contains(id);
        row.count = int(below.size());
        rows.append(row);
        if (row.open)
            rows.append(below);
    };
    // A favorite is at the top and not also where it belongs, or a list without folders
    // would show it twice.
    QList<Row> favorites;
    for (const Row &row : projects) {
        if (row.favorite)
            favorites.append(row);
    }
    addHeading(Favorites, tr("Favorites"), favorites);

    // Adds what is in a folder, unless a folder around it is closed. Returns how
    // many projects are in there, and how many of them are favorites.
    const std::function<std::pair<int, int>(const std::string &, int, bool)> add = [&](const std::string &in, int depth, bool shown) {
        auto &folders = foldersIn[in];
        std::sort(folders.begin(), folders.end(), [](const Folder *a, const Folder *b) {
            return nameBefore(toQt(a->name), toQt(b->name));
        });
        int count = 0;
        int starred = 0;
        for (const Folder *folder : folders) {
            Row row;
            row.id = toQt(folder->id);
            row.name = toQt(folder->name);
            row.isFolder = true;
            row.depth = depth;
            row.open = folder->open;
            const qsizetype place = rows.size();
            if (shown)
                rows.append(row);
            const auto [inside, favorite] = add(folder->id, depth + 1, shown && folder->open);
            if (shown) {
                rows[place].count = inside;
                rows[place].starred = favorite;
            }
            count += inside;
            starred += favorite;
        }
        QList<Row> here;
        for (Row row : projectsIn[in]) {
            row.depth = depth;
            if (!row.favorite)
                here.append(row);
        }
        // Right below the favorites, these could be taken for more of them.
        if (in.empty() && !favorites.isEmpty())
            addHeading(Others, foldersIn[in].isEmpty() ? tr("Other projects") : tr("In no folder"), here);
        else if (shown)
            rows.append(here);
        count += int(projectsIn[in].size());
        starred += int(projectsIn[in].size() - here.size());
        return std::pair(count, starred);
    };
    m_matching = add({}, 0, true).first;
    show(rows);
}

// Changes only the rows that differ, so that the list keeps its place.
void ProjectList::show(const QList<Row> &rows)
{
    const qsizetype most = std::min(rows.size(), m_rows.size());
    qsizetype start = 0;
    while (start < most && rows[start].id == m_rows[start].id)
        ++start;
    qsizetype end = 0;
    while (end < most - start && rows[rows.size() - 1 - end].id == m_rows[m_rows.size() - 1 - end].id)
        ++end;
    if (m_rows.size() > start + end) {
        beginRemoveRows({}, int(start), int(m_rows.size() - end - 1));
        m_rows.remove(start, m_rows.size() - start - end);
        endRemoveRows();
    }
    if (rows.size() > start + end) {
        beginInsertRows({}, int(start), int(rows.size() - end - 1));
        for (qsizetype i = start; i < rows.size() - end; ++i)
            m_rows.insert(i, rows[i]);
        endInsertRows();
    }
    m_rows = rows;
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(int(m_rows.size()) - 1));
    emit rowsChanged();
}

void ProjectList::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    emit viewChanged();
    refresh();
}

void ProjectList::setSort(int sort)
{
    if (sort == m_sort || sort < ByOpened || sort > ByName)
        return;
    m_sort = sort;
    m_library.sort = SortWords[sort];
    m_store.saveLibrary(m_library); // only a convenience, so a failure is not reported
    emit viewChanged();
    refresh();
}

void ProjectList::setOpenedFilter(int filter)
{
    m_openedFilter = filter;
    emit viewChanged();
    refresh();
}

void ProjectList::setCreatedFilter(int filter)
{
    m_createdFilter = filter;
    emit viewChanged();
    refresh();
}

void ProjectList::clear()
{
    m_search.clear();
    m_openedFilter = AnyTime;
    m_createdFilter = AnyTime;
    emit viewChanged();
    refresh();
}

void ProjectList::setOpen(const QString &folder, bool open)
{
    if (folder == Favorites || folder == Others) {
        if (open)
            m_closed.remove(folder);
        else
            m_closed.insert(folder);
        return refresh();
    }
    Folder *found = m_library.find(folder.toStdString());
    if (!found)
        return;
    found->open = open;
    m_store.saveLibrary(m_library); // only a convenience, so a failure is not reported
    refresh();
}

QString ProjectList::keep(const Library &library)
{
    const QString error = m_store.saveLibrary(library);
    if (!error.isEmpty())
        return error;
    m_library = library;
    refresh();
    return {};
}

QString ProjectList::folderNameProblem(const QString &name, const std::string &in, const std::string &self) const
{
    if (name.isEmpty())
        return tr("Type a name for the folder, such as Health.");
    for (const Folder &folder : m_library.folders) {
        if (folder.parent == in && folder.id != self
            && toQt(folder.name).compare(name, Qt::CaseInsensitive) == 0)
            return tr("There is already a folder called %1 in the same place. Use a different name.")
                .arg(toQt(folder.name));
    }
    return {};
}

QString ProjectList::createFolder(const QString &name, const QString &in)
{
    const QString wanted = name.simplified();
    const std::string parent = in.toStdString();
    const QString problem = folderNameProblem(wanted, parent, {});
    if (!problem.isEmpty())
        return problem;
    Library library = m_library;
    library.folders.push_back({QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(),
                               wanted.toStdString(), parent, true});
    // The new folder has to be in sight.
    for (Folder *at = library.find(parent); at; at = library.find(at->parent))
        at->open = true;
    return keep(library);
}

QString ProjectList::editFolder(const QString &id, const QString &name, const QString &in)
{
    const QString wanted = name.simplified();
    const std::string parent = in.toStdString();
    Library library = m_library;
    Folder *folder = library.find(id.toStdString());
    if (!folder)
        return {};
    if (library.isWithin(parent, folder->id))
        return tr("A folder can't go inside itself.");
    const QString problem = folderNameProblem(wanted, parent, folder->id);
    if (!problem.isEmpty())
        return problem;
    folder->name = wanted.toStdString();
    folder->parent = parent;
    return keep(library);
}

QString ProjectList::deleteFolder(const QString &id)
{
    Library library = m_library;
    library.removeFolder(id.toStdString());
    return keep(library);
}

QString ProjectList::moveProject(const QString &id, const QString &to)
{
    Library library = m_library;
    library.projects[id.toStdString()].folder = to.toStdString();
    return keep(library);
}

QString ProjectList::setFavorite(const QString &project, bool favorite)
{
    Library library = m_library;
    library.projects[project.toStdString()].favorite = favorite;
    return keep(library);
}

QVariantList ProjectList::places(const QString &id) const
{
    const std::string self = id.toStdString();
    const Folder *moving = m_library.find(self);
    const auto entry = m_library.projects.find(self);
    const std::string now = moving ? moving->parent
        : entry != m_library.projects.end() ? entry->second.folder : std::string();
    QList<QPair<QString, QString>> folders; // path and id
    for (const Folder &folder : m_library.folders) {
        if (!moving || !m_library.isWithin(folder.id, self))
            folders.append({pathOf(folder.id), toQt(folder.id)});
    }
    std::sort(folders.begin(), folders.end(), [](const auto &a, const auto &b) {
        return nameBefore(a.first, b.first);
    });
    folders.prepend({tr("Not in a folder"), QString()});
    QVariantList list;
    for (const auto &[path, folder] : folders) {
        list.append(QVariantMap{{QStringLiteral("id"), folder}, {QStringLiteral("path"), path},
                                {QStringLiteral("here"), folder.toStdString() == now}});
    }
    return list;
}

void ProjectList::opened(const QString &project)
{
    m_library.projects[project.toStdString()].opened =
        QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    m_store.saveLibrary(m_library); // the project itself still opens if this fails
    refresh();
}

QString ProjectList::place(const QString &project, const QString &folder)
{
    const std::string target = folder.toStdString();
    Library library = m_library;
    if (!library.find(target))
        return {};
    library.projects[project.toStdString()].folder = target;
    for (Folder *at = library.find(target); at; at = library.find(at->parent))
        at->open = true;
    return keep(library);
}
