// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "mydatamodel.h"

#include "convert.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

MyDataModel::MyDataModel(const ProjectStore &store, std::function<const Project *()> project, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_project(std::move(project))
{
}

void MyDataModel::refresh()
{
    m_items.reset();
    emit changed();
}

QString MyDataModel::usedIn(const ProjectStore::Held &held, const QString &except)
{
    QStringList names = held.projects;
    names.removeOne(except);
    for (const QString &name : held.deletedProjects)
        names.append(tr("%1 (deleted)").arg(name));
    return QLocale().createSeparatedList(names);
}

QVariantMap MyDataModel::described(const ProjectStore::Held &held) const
{
    const QLocale locale;
    const auto date = [&locale](Day day) { return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy")); };
    const bool isDeleted = held.memory && held.memory->deleted;
    QStringList about{held.memory ? tr("From memory") : held.source.isEmpty() ? tr("Logged here") : tr("From %1").arg(held.source)};
    if (!held.memory)
        about.append(held.summary.records == 1 ? tr("1 entry") : tr("%1 entries").arg(locale.toString(qlonglong(held.summary.records))));
    if (isDeleted)
        about.append(tr("Deleted"));
    const auto days = held.memory ? std::optional(DayRange{held.memory->first, held.memory->last}) : held.summary.days;
    if (days)
        about.append(days->first == days->last ? date(days->first) : tr("%1 to %2").arg(date(days->first), date(days->last)));

    const Project *project = m_project();
    QString onlyIn;
    if (!held.onlyIn.isEmpty()) {
        const Project *one = m_store.find(held.onlyIn);
        onlyIn = one ? toQt(one->name) : tr("a deleted project");
    }
    const QString used = usedIn(held);
    const auto month = [&locale](Day day) { return locale.toString(toQt(day), QStringLiteral("MMM yyyy")); };
    const QString when = !days ? QString() : month(days->first) == month(days->last) ? month(days->first)
        : tr("%1 to %2").arg(month(days->first), month(days->last));
    return {{QStringLiteral("key"), held.id},
            {QStringLiteral("name"), held.name},
            {QStringLiteral("about"), about.join(QStringLiteral(" \u00b7 "))},
            {QStringLiteral("used"), isDeleted ? tr("It no longer shows anywhere, and can come back.")
                                         : used.isEmpty() ? tr("No project uses it now.") : tr("Used in %1.").arg(used)},
            {QStringLiteral("others"), usedIn(held, project ? toQt(project->name) : QString())},
            {QStringLiteral("deleted"), isDeleted},
            {QStringLiteral("onlyIn"), onlyIn},
            {QStringLiteral("isMemory"), held.memory.has_value()},
            {QStringLiteral("kind"), int(held.reading.kind)},
            {QStringLiteral("charted"), held.reading.canBeCharted()},
            {QStringLiteral("archived"), held.reading.medication.plan.archived},
            {QStringLiteral("records"), qlonglong(held.summary.records)},
            {QStringLiteral("from"), held.source.isEmpty() ? tr("Logged here") : held.source},
            {QStringLiteral("when"), when},
            {QStringLiteral("last"), days ? days->last.number() : 0},
            {QStringLiteral("usedIn"), used}};
}

QVariantList MyDataModel::items() const
{
    if (!m_items) {
        m_items.emplace();
        for (const ProjectStore::Held &held : m_store.held())
            m_items->append(described(held));
    }
    return *m_items;
}

QVariantList MyDataModel::offered() const
{
    QVariantList list;
    const Project *project = m_project();
    if (!project)
        return list;
    for (const ProjectStore::Held &held : m_store.heldFor(*project))
        list.append(described(held));
    return list;
}

QVariantList MyDataModel::deletedProjects() const
{
    QVariantList list;
    for (const ProjectStore::Deleted &project : m_store.deletedProjects())
        list.append(QVariantMap{{QStringLiteral("id"), project.id}, {QStringLiteral("name"), project.name},
                                {QStringLiteral("when"), tr("Deleted on %1").arg(QLocale().toString(project.when, QStringLiteral("MMM d, yyyy")))}});
    return list;
}
