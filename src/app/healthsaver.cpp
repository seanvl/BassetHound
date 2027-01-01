// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "healthsaver.h"

#include "convert.h"

#include <QDateTime>
#include <QUuid>

#include <algorithm>

using namespace basset;

namespace {
constexpr qint64 Minute = 60 * 1000;
constexpr qint64 FullDay = 24 * 60 * Minute;
constexpr qint64 Noon = FullDay / 2;

qint64 onClock(const When &when)
{
    return when.day.number() * FullDay + (when.isWholeDay() ? Noon : when.milliseconds);
}

// How far ahead of UTC the clock here was then.
int offsetAt(const When &when)
{
    const QTime time = QTime::fromMSecsSinceStartOfDay(int(onClock(when) % FullDay));
    return QDateTime(toQt(when.day), time).offsetFromUtc() / 60;
}

// A mood for a whole day gets a time, because the health app needs one. The day may not be
// over, and the health app takes nothing from later than now.
HealthRecords::Moment momentOf(const Record &record)
{
    const int offset = record.health->offset;
    const qint64 utc = onClock(record.when) - offset * Minute;
    return {record.when.isWholeDay() ? std::min(utc, QDateTime::currentMSecsSinceEpoch()) : utc, offset};
}
}

HealthSaver::HealthSaver(ProjectStore &store, std::function<const Library &()> library,
                         std::function<bool(const Library &)> saveLibrary, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_library(std::move(library))
    , m_saveLibrary(std::move(saveLibrary))
{
    using namespace std::chrono_literals;
    m_patience.setSingleShot(true);
    setPatience(1min);
    connect(&m_patience, &QTimer::timeout, this, &HealthSaver::tellSilence);
}

void HealthSaver::setWriter(std::unique_ptr<HealthWriter> writer)
{
    m_writer = std::move(writer);
    m_busy = m_asking = false;
    m_patience.stop();
    if (m_writer) {
        connect(m_writer.get(), &HealthWriter::asked, this, &HealthSaver::takeAsked);
        connect(m_writer.get(), &HealthWriter::finished, this, &HealthSaver::takeFinished);
    }
    emit changed();
    carryOn();
}

bool HealthSaver::isForHealth(const DataSet &set)
{
    return set.source == "Apple Health" && set.reading.kind == Kind::Mood;
}

void HealthSaver::setOn(bool on)
{
    if (!m_writer || m_asking || on == this->on())
        return;
    m_problem.clear();
    if (on) {
        m_asking = true;
        m_patience.start();
        m_writer->ask();
    } else {
        Library library = m_library();
        library.savesToHealth = false;
        m_saveLibrary(library);
    }
    emit changed();
}

// An answer after this still counts.
void HealthSaver::tellSilence()
{
    if (m_asking) {
        m_asking = false; // so that the user can try again
        m_problem = tr("Apple Health has not answered yet. If you see no question from it, try again.");
    } else if (m_busy) {
        // Nothing else is sent until it answers, as it may still be at work on this.
        m_problem = tr("Apple Health has not answered, so your newest moods may not be there yet. Your entries are safe "
                       "in this app. Close the app and open it again, and it tries once more.");
    }
    emit changed();
}

void HealthSaver::takeAsked(bool allowed, const QString &error)
{
    m_asking = false;
    m_problem.clear();
    if (!m_busy)
        m_patience.stop();
    if (allowed) {
        Library library = m_library();
        library.savesToHealth = true;
        m_saveLibrary(library);
    } else {
        m_problem = !error.isEmpty() ? error
            : tr("Apple Health does not allow it. To change that, open the Health app, tap your picture, then Apps, then "
                 "Basset Hound, and turn on saving your state of mind. Then try again here.");
    }
    emit changed();
    carryOn();
}

Project HealthSaver::prepared(const Project &project)
{
    m_gone.clear();
    m_back.clear();
    Project next = project;
    const Project *before = m_store.find(toQt(project.id));
    for (DataSet &set : next.dataSets) {
        const DataSet *old = before ? before->find(set.id) : nullptr;
        if (!old || !isForHealth(set))
            continue;
        std::map<std::string, const Record *> linked;
        for (const Record &record : old->records) {
            if (record.health)
                linked[record.health->id] = &record;
        }
        for (Record &record : set.records) {
            // Only one of the seven levels has a value in the health app. None is made up for
            // a good or a rough day.
            const bool isLevel = moodLevelFromName(record.text).has_value();
            if (!record.health) {
                if (record.id == 0 && record.here && isLevel && on())
                    record.health = HealthLink{QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(), 1,
                                               offsetAt(record.when), false};
                continue;
            }
            const auto it = linked.find(record.health->id);
            if (!isLevel) {
                record.health.reset(); // and so it is among those that are gone
                continue;
            }
            const Record *was = it == linked.end() ? nullptr : it->second;
            if (was)
                linked.erase(it);
            else
                m_back.insert(record.health->id); // the user took back that it was deleted
            if (was && was->when == record.when && was->text == record.text)
                continue;
            if (!was || !(was->when == record.when))
                record.health->offset = offsetAt(record.when);
            ++record.health->version;
            record.health->saved = false;
        }
        for (const auto &[id, record] : linked)
            m_gone.insert(id);
    }
    return next;
}

void HealthSaver::projectSaved()
{
    if (!m_gone.empty() || !m_back.empty()) {
        Library library = m_library();
        std::set<std::string> leave(library.leaveHealth.begin(), library.leaveHealth.end());
        leave.insert(m_gone.begin(), m_gone.end());
        for (const std::string &id : m_back)
            leave.erase(id);
        library.leaveHealth.assign(leave.begin(), leave.end());
        m_saveLibrary(library);
        m_gone.clear();
        m_back.clear();
    }
    carryOn();
}

void HealthSaver::forEach(const std::function<void(const Record &)> &take, const QString &project) const
{
    for (const ProjectStore::Held &held : m_store.held()) {
        if (!project.isEmpty() && !held.onlyIn.isEmpty() && held.onlyIn != project)
            continue;
        const auto set = held.source == QStringLiteral("Apple Health") ? m_store.read(held.id.toStdString()) : std::nullopt;
        for (const Record &record : set ? set->records : std::vector<Record>()) {
            if (record.health)
                take(record);
        }
    }
}

void HealthSaver::carryOn()
{
    if (!on() || m_busy || m_asking)
        return;
    std::vector<HealthWriter::Mood> moods;
    m_sent.clear();
    forEach([&](const Record &record) {
        const auto level = record.health->saved ? std::nullopt : Reading().mood(record.text);
        // Health has it, even if that could not be noted. Without this it would be sent for ever.
        const auto had = m_confirmed.find(record.health->id);
        if (had != m_confirmed.end() && had->second == record.health->version)
            return;
        if (!level || !m_sent.emplace(record.health->id, record.health->version).second)
            return;
        moods.push_back({record.health->id, record.health->version, momentOf(record), *level, record.when.isWholeDay()});
    });
    m_sentGone = m_library().leaveHealth;
    if (moods.empty() && m_sentGone.empty())
        return;
    m_busy = true;
    m_patience.start();
    m_writer->change(moods, m_sentGone);
}

void HealthSaver::takeFinished(bool done, const QString &error)
{
    m_busy = false;
    m_patience.stop();
    m_problem.clear();
    if (!done) {
        // It is tried again with the next entry, and when the app starts.
        m_problem = tr("Apple Health did not save it (%1). Your entries are safe in this app, and it tries again later.")
                        .arg(error.isEmpty() ? tr("no reason given") : error);
        emit changed();
        return;
    }
    if (!m_sentGone.empty()) {
        Library library = m_library();
        auto &leave = library.leaveHealth;
        leave.erase(std::remove_if(leave.begin(), leave.end(), [this](const std::string &id) {
            return std::find(m_sentGone.begin(), m_sentGone.end(), id) != m_sentGone.end();
        }), leave.end());
        // Without this it would be asked again at once, and for ever.
        if (!m_saveLibrary(library))
            return emit changed();
    }
    for (const auto &[id, version] : m_sent)
        m_confirmed[id] = version;
    m_problem = m_sent.empty() ? QString() : m_store.markInHealth(m_sent);
    emit changed();
    if (m_problem.isEmpty())
        carryOn(); // what was logged in the meantime
}

std::set<std::string> HealthSaver::ids(const QString &project) const
{
    const auto &leave = m_library().leaveHealth;
    std::set<std::string> ids(leave.begin(), leave.end());
    forEach([&](const Record &record) { ids.insert(record.health->id); }, project);
    return ids;
}

std::set<std::string> HealthSaver::savedIds() const
{
    std::set<std::string> ids;
    forEach([&](const Record &record) {
        if (record.health->saved)
            ids.insert(record.health->id);
    });
    return ids;
}
