// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "groupsmodel.h"

#include "convert.h"

#include <algorithm>
#include <utility>

using namespace basset;

GroupsModel::GroupsModel(std::function<const Project *()> project,
                         std::function<bool(const Project &)> save, QObject *parent)
    : QObject(parent)
    , m_project(std::move(project))
    , m_save(std::move(save))
{
}

void GroupsModel::refresh()
{
    const Project *project = m_project();
    const DataSet *set = project ? project->mainMeasure() : nullptr;
    m_made = set && set->reading.isAboutMood() && !set->reading.groups.empty();
    // A mood that was only ever logged as a yes or no has no levels to group.
    m_fits = m_made;
    if (set && set->reading.isAboutMood() && !m_fits) {
        const Reading mood = set->reading.asMood();
        m_fits = std::any_of(set->shown().begin(), set->shown().end(),
                             [&](const Record &record) { return mood.value(record.text).has_value(); });
    }
    emit refreshed();
}

void GroupsModel::start()
{
    const Project *project = m_project();
    const DataSet *set = project ? project->mainMeasure() : nullptr;
    if (set && m_fits)
        startWith(*set);
}

void GroupsModel::startWith(const DataSet &set)
{
    m_groups = set.reading.groups.empty() ? suggestedGroups() : set.reading.groups;
    m_days = daysAtLevels(daily(set.shown(), set.reading.asMood()));
    setError({}, -1);
    emit changed();
}

void GroupsModel::startOver()
{
    m_groups = suggestedGroups();
    setError({}, -1);
    emit changed();
}

QVariantList GroupsModel::groupList() const
{
    QVariantList list;
    for (size_t i = 0; i < m_groups.size(); ++i) {
        QVariantList levels;
        for (int level = topLevel(m_groups, i); level >= m_groups[i].from; --level) {
            const int days = m_days[size_t(level + 3)];
            levels.append(QVariantMap{{QStringLiteral("name"), toQt(moodLevelName(level))},
                                      {QStringLiteral("level"), level},
                                      {QStringLiteral("days"), days == 1 ? tr("1 day") : tr("%1 days").arg(days)},
                                      {QStringLiteral("canSplit"), level > m_groups[i].from}});
        }
        list.append(QVariantMap{{QStringLiteral("name"), toQt(m_groups[i].name)},
                                {QStringLiteral("levels"), levels},
                                {QStringLiteral("canJoin"), m_groups.size() > 2 && i + 1 < m_groups.size()}});
    }
    return list;
}

void GroupsModel::rename(int group, const QString &name)
{
    if (group < 0 || size_t(group) >= m_groups.size())
        return;
    // The list on the screen has the name already, so it stays as it is while typing.
    m_groups[size_t(group)].name = name.simplified().toStdString();
    setError({}, -1);
}

void GroupsModel::split(int group, int level)
{
    if (group < 0)
        return;
    splitGroup(m_groups, size_t(group), level - 1);
    setError({}, -1);
    emit changed();
}

void GroupsModel::join(int group)
{
    if (group < 0)
        return;
    joinGroups(m_groups, size_t(group));
    setError({}, -1);
    emit changed();
}

bool GroupsModel::check()
{
    for (size_t i = 0; i < m_groups.size(); ++i) {
        const QString name = toQt(m_groups[i].name);
        if (name.isEmpty()) {
            setError(tr("This group has no name. Type one, such as Good days."), int(i));
            return false;
        }
        for (size_t earlier = 0; earlier < i; ++earlier) {
            if (toQt(m_groups[earlier].name).compare(name, Qt::CaseInsensitive) == 0) {
                setError(tr("Two groups are called %1. Give one of them a different name.").arg(name), int(i));
                return false;
            }
        }
    }
    return areWhole(m_groups);
}

bool GroupsModel::save()
{
    const Project *old = m_project();
    const DataSet *set = old ? old->mainMeasure() : nullptr;
    if (!set || !check())
        return false;
    Project project = *old;
    const auto it = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                 [set](const DataSet &other) { return other.id == set->id; });
    it->reading.groups = m_groups;
    project.view = View::Groups;
    return m_save(project);
}

void GroupsModel::setError(const QString &error, int group)
{
    if (m_error == error && m_wrong == group)
        return;
    m_error = error;
    m_wrong = group;
    emit errorChanged();
}
