// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "checkmodel.h"

#include "convert.h"
#include "logmodel.h"
#include "recipes.h"

#include <QLocale>

#include <algorithm>

using namespace basset;

namespace {
constexpr const char *Source = "Apple Health";

// "6 of Mood", in words that fit what it is.
QString counted(const DataSet &set, size_t count)
{
    const QString number = QLocale().toString(qulonglong(count));
    const QString name = toQt(set.reading.name);
    if (set.reading.kind == Kind::Number && set.reading.entry != Entry::Count)
        return count == 1 ? CheckModel::tr("%1: 1 day").arg(name) : CheckModel::tr("%1: %2 days").arg(name, number);
    return count == 1 ? CheckModel::tr("%1: 1 entry").arg(name) : CheckModel::tr("%1: %2 entries").arg(name, number);
}

QString lines(const QStringList &list)
{
    return list.join(u'\n');
}
}

CheckModel::CheckModel(std::function<const Project *()> project, std::function<QList<Project>()> all, QObject *parent)
    : QObject(parent)
    , m_project(std::move(project))
    , m_all(std::move(all))
{
}

std::optional<HealthReader::Kinds> CheckModel::kindsIn(const Project &project)
{
    HealthReader::Kinds kinds{false, false, false, false};
    bool any = false;
    for (const DataSet &set : project.dataSets) {
        if (set.source != Source || set.reading.kind == Kind::LeaveOut)
            continue;
        any = true;
        (set.column == "Mood" ? kinds.mood : set.column == "Sleep" ? kinds.sleep
             : set.column == "Steps" ? kinds.steps : kinds.medications) = true;
    }
    return any ? std::optional(kinds) : std::nullopt;
}

bool CheckModel::read(const HealthRecords &records, const std::set<std::string> &missing)
{
    m_refresh = {};
    const Project *project = m_project();
    FileError error;
    // Without other records there is only what this app saved there itself.
    const ImportDraft draft = records.isEmpty() ? ImportDraft() : readHealth(records, healthRecipe(), error);
    if (project && error.title.empty())
        m_refresh = lookForNews(*project, draft, rulesForCheck(*project, m_all()), missing);
    emit changed();
    return error.title.empty();
}

QString CheckModel::text() const
{
    const Project *project = m_project();
    if (!project)
        return {};
    if (nothingNew())
        return tr("Everything Apple Health has for this project is here already.");
    QStringList added;
    QStringList updated;
    for (const News &news : m_refresh.news) {
        const DataSet &set = project->dataSets[news.set];
        if (!news.added.empty())
            added.append(counted(set, news.added.size()));
        if (!news.updated.empty())
            updated.append(counted(set, news.updated.size()));
    }
    QStringList parts;
    if (!added.isEmpty())
        parts.append(tr("This will be added:") + u'\n' + lines(added));
    if (!updated.isEmpty())
        parts.append(tr("Apple Health has newer figures for these, and they will be used:") + u'\n' + lines(updated));
    if (parts.isEmpty())
        parts.append(tr("There is nothing to add, only something to decide."));
    return parts.join(QStringLiteral("\n\n"));
}

QVariantList CheckModel::questions() const
{
    QVariantList list;
    const Project *project = m_project();
    if (!project)
        return list;
    for (const Question &question : m_refresh.questions) {
        const DataSet &set = project->dataSets[question.set];
        const QString name = toQt(set.reading.name);
        const Question::Item &item = question.items.front();
        const auto shown = [&](const Record &record) { return LogModel::shown(set.reading, record.text); };
        const QString ours = shown(item.ours);
        const QString theirs = shown(item.theirs);
        const QString when = LogModel::fullDate(item.ours.when);
        const bool isOne = question.items.size() == 1;
        const QString count = QLocale().toString(qulonglong(question.items.size()));
        QString title;
        QString text;
        QString yes;
        QString no;
        switch (question.what) {
        case Question::Changed:
            title = isOne ? tr("%1: one entry was changed").arg(name) : tr("%1: %2 entries were changed").arg(name, count);
            text = tr("%1 is %2 here, and %3 in Apple Health.").arg(when, ours, theirs);
            // Two moods can have the same name and still differ.
            if (ours == theirs)
                text = tr("%1 is %2 here and in Apple Health, but not exactly the same.").arg(when, ours);
            yes = isOne && ours != theirs ? tr("Use %1").arg(theirs) : tr("Use Apple Health's");
            no = isOne && ours != theirs ? tr("Keep %1").arg(ours) : tr("Keep what is here");
            break;
        case Question::Gone:
            title = isOne ? tr("%1: one entry is gone from Apple Health").arg(name)
                          : tr("%1: %2 entries are gone from Apple Health").arg(name, count);
            text = tr("%1, %2.").arg(when, ours);
            yes = isOne ? tr("Take it out here too") : tr("Take them out here too");
            no = isOne ? tr("Keep it here") : tr("Keep them here");
            break;
        case Question::Twice:
            title = isOne ? tr("%1: is this the same one twice?").arg(name)
                          : tr("%1: are these %2 the same ones twice?").arg(name, count);
            text = item.ours.when.isWholeDay()
                ? tr("%1: you logged %2 here, and Apple Health has %3.").arg(when, ours, theirs)
                : tr("%1: you logged %2 here, and Apple Health has %3 at %4.")
                      .arg(when, ours, theirs, LogModel::clockTime(item.theirs.when));
            yes = isOne ? tr("Yes, count it once") : tr("Yes, count them once");
            no = tr("No, keep both");
            break;
        }
        if (!isOne)
            text = tr("The first one: %1").arg(text);
        list.append(QVariantMap{{QStringLiteral("title"), title}, {QStringLiteral("text"), text},
                                {QStringLiteral("yes"), yes}, {QStringLiteral("no"), no},
                                {QStringLiteral("answer"), question.answer ? int(*question.answer) : -1}});
    }
    return list;
}

int CheckModel::unanswered() const
{
    return int(std::count_if(m_refresh.questions.begin(), m_refresh.questions.end(),
                             [](const Question &question) { return !question.answer; }));
}

QString CheckModel::others() const
{
    QStringList names;
    for (const std::string &name : m_refresh.others)
        names.append(toQt(name));
    return names.isEmpty() ? QString()
                           : tr("Not in this project yet: %1. You can add it with \u201cChoose what to bring in\u201d.")
                                 .arg(QLocale().createSeparatedList(names));
}

void CheckModel::answer(int question, bool yes)
{
    if (question < 0 || size_t(question) >= m_refresh.questions.size())
        return;
    m_refresh.questions[size_t(question)].answer = yes;
    emit changed();
}

std::optional<Project> CheckModel::withPlans() const
{
    const Project *project = m_project();
    if (!project || m_refresh.plans.empty())
        return std::nullopt;
    Project result = *project;
    applyPlans(m_refresh, result);
    return result;
}

std::optional<Project> CheckModel::finished() const
{
    const Project *project = m_project();
    if (!project)
        return std::nullopt;
    Project result = *project;
    apply(m_refresh, result);
    return result;
}
