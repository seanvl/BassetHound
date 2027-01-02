// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "memorymodel.h"

#include "convert.h"
#include "importfile.h"
#include "logmodel.h"
#include "memorytext.h"

#include <QLocale>

#include <algorithm>
#include <utility>

using namespace basset;

namespace {
const QString Chart = QStringLiteral("chart");
const QString One = QStringLiteral("one");
const QString Form = QStringLiteral("form");
const QString Question = QStringLiteral("question");

QString dated(Day day)
{
    return QLocale().toString(toQt(day), QStringLiteral("MMM d, yyyy"));
}

QString datesOf(const Memory &memory)
{
    return memory.first == memory.last ? dated(memory.first)
                                       : MemoryModel::tr("%1 to %2").arg(dated(memory.first), dated(memory.last));
}
}

MemoryModel::MemoryModel(Source source, QObject *parent)
    : QObject(parent)
    , m_source(std::move(source))
{
}

Day MemoryModel::today() const
{
    return fromQt(m_today());
}

void MemoryModel::refresh()
{
    if (!find(m_counting))
        m_counting.clear();
    emit changed();
}

void MemoryModel::startOver()
{
    m_days = 182;
    m_step.clear();
    m_one.clear();
    clear();
}

void MemoryModel::setDays(int days)
{
    if (days == m_days)
        return;
    m_days = days;
    emit changed();
}

const Memory *MemoryModel::find(const QString &key) const
{
    const Project *project = m_source.project();
    const Memory *memory = project ? project->findMemory(key.toStdString()) : nullptr;
    return memory && !memory->deleted ? memory : nullptr;
}

QString MemoryModel::nameOf(const std::string &about) const
{
    if (about.empty())
        return {};
    const Project *project = m_source.project();
    if (const DataSet *set = project ? project->find(about) : nullptr)
        return toQt(set->reading.name);
    const auto set = m_source.data(about);
    return set ? toQt(set->reading.name) : QString();
}

QVariantMap MemoryModel::described(const Memory &memory) const
{
    const QString about = nameOf(memory.about);
    QString dates = memory.stillGoing ? tr("%1, still going when you last said so").arg(datesOf(memory)) : datesOf(memory);
    return {{QStringLiteral("key"), toQt(memory.id)},
            {QStringLiteral("text"), MemoryText::quoted(memory)},
            {QStringLiteral("dates"), dates},
            {QStringLiteral("about"), about},
            {QStringLiteral("shown"), memory.shown},
            {QStringLiteral("onlyHere"), !memory.onlyIn.empty()},
            {QStringLiteral("since"), dated(memory.first)},
            {QStringLiteral("day"), dated(memory.last)}};
}

QVariantList MemoryModel::items() const
{
    QVariantList list;
    const Project *project = m_source.project();
    for (const Memory &memory : project ? project->memories : std::vector<Memory>()) {
        if (!memory.deleted)
            list.append(described(memory));
    }
    return list;
}

QVariantList MemoryModel::openItems() const
{
    QVariantList list;
    const Project *project = m_source.project();
    for (const Memory &memory : project ? project->memories : std::vector<Memory>()) {
        if (!memory.deleted && memory.stillGoing && memory.last < today())
            list.append(described(memory));
    }
    return list;
}

QVariantMap MemoryModel::one() const
{
    const Memory *memory = find(m_one);
    return memory ? described(*memory) : QVariantMap();
}

std::optional<MemoryMatch> MemoryModel::match(const Memory &memory) const
{
    const Project *project = m_source.project();
    const DataSet *measure = project ? project->mainMeasure() : nullptr;
    const Series series = m_source.series(m_days);
    if (!measure || series.values.empty())
        return std::nullopt;
    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    std::set<Day> recorded;
    if (!memory.about.empty()) {
        const DataSet *own = project->find(memory.about);
        const auto other = own ? std::nullopt : m_source.data(memory.about);
        if (own || other)
            recorded = daysWithRecords(own ? *own : *other, to);
    }
    return matchMemory(measureDays(*project, *measure, m_source.reading()), memory, recorded, from, to);
}

QString MemoryModel::whyNot() const
{
    const Memory *memory = find(m_one);
    const Project *project = m_source.project();
    const DataSet *measure = project ? project->mainMeasure() : nullptr;
    if (!memory || !measure)
        return tr("There is no chart to compare it with. It stays as background.");
    const QString name = toQt(measure->reading.name);
    if (memory->about == measure->id)
        return tr("This is about %1, which is also what the chart shows. It can't be compared with itself, so this "
                  "one is always background.").arg(name);
    const auto found = match(*memory);
    if (found && found->recorded > 0 && !isEnough(*found))
        return tr("On %1 days of the chart there are records of %2, and those are always used before your memory. Too "
                  "few days are left to compare, so this one stays as background.")
            .arg(found->recorded).arg(nameOf(memory->about));
    if (!found || !isEnough(*found))
        return tr("On the dates of the chart there are too few days with %1 to compare, either in this time or "
                  "outside it. A longer time range on the chart can help. Until then it stays as background.").arg(name);
    return {};
}

QVariantMap MemoryModel::question() const
{
    const Memory *memory = find(m_one);
    const auto found = memory ? match(*memory) : std::nullopt;
    if (!found)
        return {};
    return {{QStringLiteral("inside"), found->inside},
            {QStringLiteral("others"), found->others},
            {QStringLiteral("measure"), toQt(m_source.project()->mainMeasure()->reading.name)},
            {QStringLiteral("leftOut"), MemoryText::leftOut(found->recorded, nameOf(memory->about))}};
}

QVariantMap MemoryModel::answer() const
{
    const Memory *memory = find(m_counting);
    const auto found = memory ? match(*memory) : std::nullopt;
    if (!found)
        return {};
    // The user can have picked fewer days by now.
    if (!isEnough(*found))
        return {{QStringLiteral("verdict"), tr("Relies on memory, not on records")},
                {QStringLiteral("sentence"), tr("Not enough days to say anything about %1.").arg(MemoryText::quoted(*memory))},
                {QStringLiteral("more"), tr("Try a longer time range.")}};
    return MemoryText::of(*m_source.project()->mainMeasure(), m_source.reading(), *memory, *found, nameOf(memory->about));
}

QVariantMap MemoryModel::place(const QString &key) const
{
    const Memory *memory = find(key);
    const auto range = m_source.range(m_days);
    if (!memory || !range)
        return {};
    if (memory->last < range->first)
        return {{QStringLiteral("outside"), tr("Before these dates: %1").arg(datesOf(*memory))}};
    if (range->last < memory->first)
        return {{QStringLiteral("outside"), tr("After these dates: %1").arg(datesOf(*memory))}};
    const int first = range->first.number();
    const double all = range->last.number() - first + 1;
    const int from = std::max(memory->first.number(), first);
    const int to = std::min(memory->last.number(), range->last.number()) + 1;
    return {{QStringLiteral("left"), (from - first) / all}, {QStringLiteral("width"), (to - from) / all}};
}

QString MemoryModel::on(Day day) const
{
    QStringList said;
    const Project *project = m_source.project();
    for (const Memory &memory : project ? project->memories : std::vector<Memory>()) {
        if (!memory.deleted && memory.shown && memory.covers(day))
            said.append(tr("From memory: %1").arg(MemoryText::quoted(memory)));
    }
    return said.join(QStringLiteral(". "));
}

void MemoryModel::goTo(const QString &step)
{
    m_step = step;
    m_message.clear();
    m_deleted.clear();
    m_counting.clear();
    emit changed();
    emit pageWanted(QStringLiteral("memory"));
}

void MemoryModel::leave(const QString &message)
{
    const QString to = std::exchange(m_from, Chart);
    emit pageWanted(to);
    m_message = message;
    emit changed();
}

void MemoryModel::show(const QString &key, const QString &from)
{
    if (!find(key))
        return;
    m_one = key;
    m_from = from;
    goTo(One);
}

void MemoryModel::add(const QString &from)
{
    m_one.clear();
    m_from = from;
    Memory memory;
    memory.first = memory.last = today();
    fill(memory);
    goTo(Form);
}

void MemoryModel::change()
{
    if (const Memory *memory = find(m_one)) {
        fill(*memory);
        goTo(Form);
    }
}

void MemoryModel::ask()
{
    if (whyNot().isEmpty())
        goTo(Question);
}

void MemoryModel::back()
{
    if (m_step != One && find(m_one) && m_from != QStringLiteral("log"))
        goTo(One);
    else
        leave({});
}

void MemoryModel::fill(const Memory &memory)
{
    m_errors.clear();
    m_form = {{QStringLiteral("key"), toQt(memory.id)},
              {QStringLiteral("text"), toQt(memory.text)},
              {QStringLiteral("first"), LogModel::dayText(memory.first)},
              {QStringLiteral("last"), LogModel::dayText(memory.last)},
              {QStringLiteral("stillGoing"), memory.stillGoing},
              {QStringLiteral("about"), nameOf(memory.about).isEmpty() ? QString() : toQt(memory.about)},
              {QStringLiteral("onlyHere"), !memory.onlyIn.empty()}};
    emit formChanged();
}

QVariantList MemoryModel::aboutChoices() const
{
    QVariantList list{QVariantMap{{QStringLiteral("key"), QString()}, {QStringLiteral("name"), tr("No")}}};
    const Project *project = m_source.project();
    const std::string chosen = m_form[QStringLiteral("about")].toString().toStdString();
    bool isThere = chosen.empty();
    for (const DataSet &set : project ? project->dataSets : std::vector<DataSet>()) {
        if (set.reading.kind == Kind::Note || set.reading.kind == Kind::LeaveOut)
            continue;
        isThere = isThere || set.id == chosen;
        list.append(QVariantMap{{QStringLiteral("key"), toQt(set.id)}, {QStringLiteral("name"), toQt(set.reading.name)}});
    }
    // It was chosen in another project.
    if (!isThere)
        list.append(QVariantMap{{QStringLiteral("key"), toQt(chosen)}, {QStringLiteral("name"), nameOf(chosen)}});
    return list;
}

void MemoryModel::enter(const QString &name, const QVariant &value)
{
    if (m_form[name] == value)
        return;
    m_form[name] = value;
    m_errors.remove(name);
    emit formChanged();
}

void MemoryModel::enterLast(int days)
{
    m_errors.clear();
    m_form[QStringLiteral("first")] = LogModel::dayText(Day(today().number() - days + 1));
    m_form[QStringLiteral("last")] = LogModel::dayText(today());
    emit formChanged();
}

bool MemoryModel::isLast(int days) const
{
    return m_form[QStringLiteral("first")] == LogModel::dayText(Day(today().number() - days + 1))
        && (m_form[QStringLiteral("stillGoing")].toBool() || m_form[QStringLiteral("last")] == LogModel::dayText(today()));
}

bool MemoryModel::keep(const Memory &memory)
{
    Project project = *m_source.project();
    const auto old = std::find_if(project.memories.begin(), project.memories.end(),
                                  [&](const Memory &other) { return other.id == memory.id; });
    if (old == project.memories.end())
        project.memories.push_back(memory);
    else
        *old = memory;
    return m_source.save(project);
}

bool MemoryModel::save()
{
    if (!m_source.project())
        return false;
    const Memory *old = find(m_form[QStringLiteral("key")].toString());
    Memory memory = old ? *old : Memory();
    const bool stillGoing = m_form[QStringLiteral("stillGoing")].toBool();
    const QString text = m_form[QStringLiteral("text")].toString().simplified();
    m_errors.clear();
    if (text.isEmpty())
        m_errors[QStringLiteral("text")] = tr("Write what you remember, in your own words.");
    QString error;
    const auto first = LogModel::readDay(m_form[QStringLiteral("first")].toString(), today(), error);
    if (!error.isEmpty())
        m_errors[QStringLiteral("first")] = error;
    // What was still going stays as it was last confirmed. Changing its words says nothing new.
    const auto last = !stillGoing ? LogModel::readDay(m_form[QStringLiteral("last")].toString(), today(), error)
        : memory.stillGoing && first && !(memory.last < *first) ? std::optional(memory.last) : std::optional(today());
    if (!last)
        m_errors[QStringLiteral("last")] = error;
    else if (first && *last < *first)
        m_errors[QStringLiteral("last")] = tr("This is before the first day.");
    if (!m_errors.isEmpty()) {
        emit formChanged();
        return false;
    }
    if (!old)
        memory.id = newId();
    memory.text = text.toStdString();
    memory.first = *first;
    memory.last = *last;
    memory.stillGoing = stillGoing;
    memory.about = m_form[QStringLiteral("about")].toString().toStdString();
    const bool onlyHere = m_form[QStringLiteral("onlyHere")].toBool();
    if (onlyHere != !memory.onlyIn.empty())
        memory.onlyIn = onlyHere ? m_source.project()->id : std::string();
    if (!keep(memory))
        return false;
    leave(tr("Saved as background: %1.").arg(MemoryText::quoted(memory)));
    return true;
}

void MemoryModel::stillTrue(const QString &key)
{
    const Memory *old = find(key);
    if (!old || !old->stillGoing)
        return;
    Memory memory = *old;
    memory.last = today();
    if (!keep(memory))
        return;
    m_deleted.clear();
    m_message = tr("Saved. %1 now runs to today.").arg(MemoryText::quoted(memory));
    emit changed();
}

void MemoryModel::ended(const QString &key)
{
    const Memory *memory = find(key);
    if (!memory)
        return;
    m_one = key;
    m_from = QStringLiteral("log");
    fill(*memory);
    m_form[QStringLiteral("stillGoing")] = false;
    emit formChanged();
    goTo(Form);
}

void MemoryModel::setShown(bool shown)
{
    const Memory *old = find(m_one);
    if (!old || old->shown == shown)
        return;
    Memory memory = *old;
    memory.shown = shown;
    keep(memory);
}

void MemoryModel::remove()
{
    const Memory *old = find(m_one);
    if (!old)
        return;
    Memory memory = *old;
    memory.deleted = true;
    if (!keep(memory))
        return;
    leave(tr("Deleted: %1.").arg(MemoryText::quoted(memory)));
    m_deleted = toQt(memory.id);
    emit changed();
}

void MemoryModel::undo()
{
    const Project *project = m_source.project();
    const Memory *old = project ? project->findMemory(m_deleted.toStdString()) : nullptr;
    if (!old)
        return;
    Memory memory = *old;
    memory.deleted = false;
    if (keep(memory))
        clear();
}

void MemoryModel::count()
{
    if (m_step != Question || !whyNot().isEmpty())
        return;
    const QString key = m_one;
    m_from = Chart;
    leave({});
    m_counting = key;
    emit changed();
}

void MemoryModel::stopCounting()
{
    if (m_counting.isEmpty())
        return;
    m_counting.clear();
    m_message = tr("Back to background. No answer uses it.");
    emit changed();
}

void MemoryModel::clear()
{
    m_message.clear();
    m_deleted.clear();
    m_counting.clear();
    emit changed();
}
