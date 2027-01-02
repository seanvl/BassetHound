// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "layerlist.h"

#include "spans.h"

#include "chartlayer.h"
#include "convert.h"
#include "layertext.h"
#include "names.h"

#include <QStringList>

#include <algorithm>

using namespace basset;

namespace {
constexpr int FewNew = 3; // up to this many new things are ticked already
constexpr size_t LongGroup = 8; // a longer one is cut short
constexpr size_t ShortGroup = 5; // to this
const QString LookedUp = QStringLiteral(":looked-up"); // no file is called this

// Every so many of a long list. A row only shows roughly what is in it, and has to be
// quick when a file brings many columns.
std::vector<Record> someOf(const std::vector<Record> &records)
{
    constexpr size_t Enough = 1000;
    std::vector<Record> some;
    for (size_t i = 0; i < records.size(); i += 1 + records.size() / Enough)
        some.push_back(records[i]);
    return some;
}

template<typename List, typename Value>
bool has(const List &list, const Value &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}
}

bool LayerList::Row::operator==(const Row &other) const
{
    return item == other.item && heading == other.heading && count == other.count && group == other.group
        && hidden == other.hidden && fold == other.fold && headingOnly == other.headingOnly;
}

LayerList::LayerList(std::function<const Project *()> project, QObject *parent)
    : QAbstractListModel(parent)
    , m_project(std::move(project))
{
}

int LayerList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : rows();
}

QHash<int, QByteArray> LayerList::roleNames() const
{
    return {{KeyRole, "key"},           {NameRole, "name"},       {HintRole, "hint"},
            {NewRole, "isNew"},         {OnRole, "on"},           {LookedUpRole, "lookedUp"},
            {WeatherRole, "weather"},   {ShapeRole, "shape"},     {HeadingRole, "heading"},
            {CountRole, "count"},       {HiddenRole, "inGroup"},  {GroupRole, "group"},
            {FoldRole, "fold"},         {HeadingOnlyRole, "headingOnly"}};
}

QVariant LayerList::data(const QModelIndex &index, int role) const
{
    const Project *project = m_project();
    if (!project || !index.isValid() || index.row() >= rows())
        return {};
    const Row &row = m_rows[size_t(index.row())];
    if (const auto *id = std::get_if<std::string>(&row.item); id && !project->find(*id))
        return {}; // deleted just now
    switch (role) {
    case KeyRole:
        return toQt(itemKey(row.item));
    case NameRole:
        return ChartLayer::nameOf(*project, row.item);
    case HintRole:
        return hint(row.item);
    case NewRole:
        return isNew(row.item);
    case OnRole:
        return isOn(row.item);
    case LookedUpRole:
        return std::holds_alternative<Layer>(row.item);
    case WeatherRole:
        return isWeather(row.item);
    case ShapeRole:
        return shape(row.item);
    case HeadingRole:
        return row.heading;
    case CountRole:
        return row.count;
    case HiddenRole:
        return row.hidden;
    case GroupRole:
        return row.group;
    case FoldRole:
        return row.fold;
    case HeadingOnlyRole:
        return row.headingOnly;
    }
    return {};
}

bool LayerList::isOn(const ChartItem &item) const
{
    return m_asking ? has(m_ticked, item) : m_project() && m_project()->shows(item);
}

bool LayerList::isNew(const ChartItem &item) const
{
    const auto *id = std::get_if<std::string>(&item);
    return id && has(m_new, *id);
}

std::vector<ChartItem> LayerList::all() const
{
    std::vector<ChartItem> items;
    const Project *project = m_project();
    if (!project)
        return items;
    for (const DataSet &set : project->dataSets)
        items.emplace_back(set.id);
    for (const Layer layer : AllLayers)
        items.emplace_back(layer);
    items.erase(std::remove_if(items.begin(), items.end(),
                               [&](const ChartItem &item) {
                                   return !project->canShow(item) && (m_asking || !project->canBringBack(item));
                               }), items.end());
    return items;
}

void LayerList::addFolded(std::vector<Row> &rows, const std::vector<ChartItem> &members,
                          const std::vector<std::string> &starts, const QString &file) const
{
    std::vector<std::string> done;
    for (size_t i = 0; i < members.size(); ++i) {
        if (starts[i].empty()) {
            rows.push_back({members[i], {}, {}, file});
            continue;
        }
        if (has(done, starts[i]))
            continue;
        done.push_back(starts[i]);
        const QString group = file + u'\n' + toQt(starts[i]);
        const bool isOpen = m_whole.contains(group);
        const size_t heading = rows.size();
        rows.push_back({members[i], toQt(starts[i]), {}, group});
        rows.back().headingOnly = true;
        rows.back().fold = isOpen ? QStringLiteral("open") : QStringLiteral("closed");
        int count = 0;
        for (size_t other = i; other < members.size(); ++other) {
            if (starts[other] != starts[i])
                continue;
            ++count;
            // What is on stays in sight.
            if (isOpen || isOn(members[other]))
                rows.push_back({members[other], {}, {}, group});
        }
        rows[heading].count = QString::number(count);
    }
}

std::vector<LayerList::Row> LayerList::makeRows() const
{
    const Project *project = m_project();
    std::vector<Row> rows;
    if (!project)
        return rows;

    // One group for each file, with new data first.
    std::vector<std::pair<QString, std::vector<ChartItem>>> groups;
    std::vector<ChartItem> items = all();
    std::stable_partition(items.begin(), items.end(), [this](const ChartItem &item) { return isNew(item); });
    for (const ChartItem &item : items) {
        const auto *id = std::get_if<std::string>(&item);
        const QString name = id ? toQt(project->find(*id)->source) : LookedUp;
        auto group = std::find_if(groups.begin(), groups.end(), [&](const auto &g) { return g.first == name; });
        if (group == groups.end())
            group = groups.insert(groups.end(), {name, {}});
        group->second.push_back(item);
    }

    const QString wanted = m_search.simplified();
    for (const auto &[name, members] : groups) {
        std::vector<ChartItem> found;
        std::copy_if(members.begin(), members.end(), std::back_inserter(found), [&](const ChartItem &item) {
            return ChartLayer::nameOf(*project, item).contains(wanted, Qt::CaseInsensitive);
        });
        const auto fresh = std::count_if(members.begin(), members.end(),
                                         [this](const ChartItem &item) { return isNew(item); });
        // The many columns of one file are in groups of their own, where their names start alike.
        std::vector<std::string> names;
        for (const ChartItem &item : members)
            names.push_back(ChartLayer::nameOf(*project, item).toStdString());
        const auto starts = name == LookedUp ? std::vector<std::string>(names.size()) : sharedStarts(names);
        const auto alone = std::count(starts.begin(), starts.end(), std::string());
        if (wanted.isEmpty() && members.size() > LongGroup && size_t(alone) * 2 < members.size()) {
            Row file{members.front(), name.isEmpty() ? tr("Logged here") : name,
                     fresh ? tr("%1 new").arg(fresh) : QString::number(members.size()), name};
            file.headingOnly = true;
            rows.push_back(std::move(file));
            addFolded(rows, members, starts, name);
            continue;
        }
        const bool cut = wanted.isEmpty() && found.size() > LongGroup && !m_whole.contains(name);
        if (cut) {
            // Those that are on stay in sight.
            std::vector<ChartItem> kept;
            size_t places = ShortGroup;
            for (const ChartItem &item : found) {
                if (places > 0 || isOn(item) || (project->shows(item) && !m_asking))
                    kept.push_back(item);
                if (places > 0)
                    --places;
            }
            found = std::move(kept);
        }
        for (size_t i = 0; i < found.size(); ++i) {
            Row row{found[i], {}, {}, name, 0};
            if (i == 0) {
                row.heading = name == LookedUp ? tr("Looked up by the app") : name.isEmpty() ? tr("Logged here") : name;
                row.count = fresh ? tr("%1 new").arg(fresh) : QString::number(members.size());
            }
            if (cut && i + 1 == found.size() && found.size() < members.size())
                row.hidden = int(members.size());
            rows.push_back(std::move(row));
        }
    }
    return rows;
}

QString LayerList::hint(const ChartItem &item) const
{
    if (const auto *layer = std::get_if<Layer>(&item))
        return LayerText::hint(*layer);
    const DataSet &set = *m_project()->find(std::get<std::string>(item));
    if (set.reading.kind == Kind::LeaveOut)
        return tr("Left out before");
    if (holdsSpans(set))
        return tr("Spans of dates");
    if (set.reading.kind == Kind::Number && set.reading.entry == Entry::Count && !set.reading.asYesNo)
        return tr("Counted each day");
    switch (layerReading(set).kind) {
    case Kind::Mood:
        return tr("Mood");
    case Kind::YesNo:
        return tr("Yes or no");
    case Kind::Category: {
        constexpr qsizetype MostWords = 3;
        std::vector<std::string> words;
        dailyWords(someOf(set.shown()), words);
        QStringList first;
        for (size_t i = 0; i < words.size() && first.size() < MostWords; ++i)
            first.append(toQt(words[i]));
        const QString text = first.join(QStringLiteral(", "));
        return words.size() > size_t(MostWords) ? tr("Category: %1 and others").arg(text) : tr("Category: %1").arg(text);
    }
    case Kind::Medication: {
        const Course course = courseOf(set.shown(), set.reading);
        QStringList doses;
        for (const Amounts &amounts : course.doses) {
            if (!amounts.empty())
                doses.append(toQt(inWords(amounts)));
        }
        const QString often = course.asNeeded ? tr("Medication, as needed") : course.isDaily() ? tr("Daily medication") : course.usualGap == 7 ? tr("Weekly medication") : tr("Medication");
        return doses.isEmpty() || doses.size() > 4 ? often : tr("%1: %2").arg(often, doses.join(QStringLiteral(", ")));
    }
    default:
        return set.reading.unit.empty() ? tr("Numbers") : tr("Numbers, in %1").arg(toQt(set.reading.unit));
    }
}

QVariantList LayerList::shape(const ChartItem &item) const
{
    constexpr int Points = 24;
    const auto *id = std::get_if<std::string>(&item);
    const DataSet *set = id ? m_project()->find(*id) : nullptr;
    if (!set || !set->reading.canBeCharted())
        return {};
    Reading reading = set->reading;
    reading.medication.unmarked = Unmarked::Unknown; // what was left out here has records
    const DailyValues days = daily(someOf(set->shown()), reading);
    if (days.size() < 3)
        return {};
    const int first = days.begin()->first.number();
    const int count = days.rbegin()->first.number() - first + 1;
    std::vector<double> sums(Points);
    std::vector<int> found(Points);
    for (const auto &[day, value] : days) {
        const auto place = size_t(qint64(day.number() - first) * Points / count);
        sums[place] += value;
        ++found[place];
    }
    std::vector<double> averages;
    for (size_t i = 0; i < sums.size(); ++i) {
        if (found[i])
            averages.push_back(sums[i] / found[i]);
    }
    const auto [low, high] = std::minmax_element(averages.begin(), averages.end());
    QVariantList shape;
    for (const double value : averages)
        shape.append(*high > *low ? (value - *low) / (*high - *low) : 0.5);
    return shape;
}

int LayerList::onCount() const
{
    const auto items = all();
    return int(std::count_if(items.begin(), items.end(), [this](const ChartItem &item) { return isOn(item); }));
}

int LayerList::offCount() const
{
    return int(all().size()) - onCount();
}

QString LayerList::newText() const
{
    const auto items = all();
    const auto fresh = std::count_if(items.begin(), items.end(), [this](const ChartItem &item) { return isNew(item); });
    return fresh == 1 ? tr("1 new thing came in from %1.").arg(m_file)
                      : tr("%1 new things came in from %2.").arg(fresh).arg(m_file);
}

void LayerList::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    refresh();
}

void LayerList::setLimit(int limit)
{
    if (limit == m_limit)
        return;
    m_limit = limit;
    emit changed();
}

void LayerList::setMessage(const QString &message)
{
    m_message = message;
    emit changed();
}

void LayerList::showAll(const QString &group)
{
    m_whole.insert(group);
    refresh();
}

void LayerList::close(const QString &group)
{
    m_whole.remove(group);
    refresh();
}

void LayerList::tick(const QString &key)
{
    const auto item = itemFromKey(key.toStdString());
    if (!m_asking || !item || !m_project() || !m_project()->canShow(*item))
        return;
    m_message.clear();
    if (const auto it = std::find(m_ticked.begin(), m_ticked.end(), *item); it != m_ticked.end())
        m_ticked.erase(it);
    else if (onCount() < m_limit)
        m_ticked.push_back(*item);
    else
        m_message = tr("The chart holds %1 at this size. Untick one first.").arg(m_limit);
    refresh();
}

bool LayerList::ask(const QString &file, const std::vector<std::string> &dataSets, const QString &wanted)
{
    m_file = file;
    m_new = dataSets;
    m_search.clear();
    m_message.clear();
    m_featured.clear();
    m_whole.clear();
    const Project *project = m_project();
    std::vector<ChartItem> fresh;
    for (const ChartItem &item : all()) {
        if (isNew(item) && !project->shows(item))
            fresh.push_back(item);
    }
    m_asking = !fresh.empty() && project->mainMeasure();
    m_ticked.clear();
    if (m_asking) {
        m_ticked = project->shownLayers();
        // What the user wants to find out about comes first.
        const auto first = itemFromKey(wanted.toStdString());
        if (first && project->canShow(*first) && !has(m_ticked, *first)) {
            if (onCount() >= m_limit)
                m_ticked.pop_back();
            m_ticked.insert(m_ticked.begin(), *first);
        }
        for (size_t i = 0; i < fresh.size() && fresh.size() <= size_t(FewNew) && onCount() < m_limit; ++i) {
            if (!has(m_ticked, fresh[i]))
                m_ticked.push_back(fresh[i]);
        }
    }
    refresh();
    return m_asking;
}

bool LayerList::allTicked() const
{
    const auto items = all();
    return std::all_of(items.begin(), items.end(), [this](const ChartItem &item) { return !isNew(item) || isOn(item); });
}

std::vector<ChartItem> LayerList::chosen() const
{
    const Project *project = m_project();
    if (!project)
        return {};
    std::vector<ChartItem> layers;
    // What was added goes right below the measure, where it is seen at once.
    std::copy_if(m_ticked.begin(), m_ticked.end(), std::back_inserter(layers),
                 [&](const ChartItem &item) { return project->canShow(item) && !project->shows(item); });
    // What can't be shown for now was not on the screen, so it stays.
    std::copy_if(project->layers.begin(), project->layers.end(), std::back_inserter(layers),
                 [&](const ChartItem &item) { return !project->canShow(item) || has(m_ticked, item); });
    return layers;
}

void LayerList::stopAsking()
{
    if (m_asking) {
        const auto first = std::find_if(m_ticked.begin(), m_ticked.end(), [this](const ChartItem &item) { return isNew(item); });
        m_featured = first == m_ticked.end() ? QString() : toQt(itemKey(*first));
    }
    m_asking = false;
    m_ticked.clear();
    m_search.clear();
    m_message.clear();
    refresh();
}

void LayerList::clear()
{
    m_new.clear();
    m_whole.clear();
    m_file.clear();
    m_asking = false;
    stopAsking();
    m_featured.clear();
}

void LayerList::refresh()
{
    std::vector<Row> rows = makeRows();
    if (rows == m_rows) { // so the list does not jump when a row is switched on
        if (!m_rows.empty())
            emit dataChanged(index(0), index(this->rows() - 1), {OnRole, NewRole});
    } else {
        beginResetModel();
        m_rows = std::move(rows);
        endResetModel();
    }
    emit changed();
}
