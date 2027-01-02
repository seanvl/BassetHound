// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "projectstore.h"

#include "convert.h"
#include "days.h"
#include "recipes.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QSaveFile>

#include <algorithm>
#include <utility>

using namespace basset;

namespace {
constexpr qint64 LogLimit = 1024 * 1024;
constexpr int MostCopies = 5;
constexpr int DaysToComeBack = 30;
constexpr auto OwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
const QString CopyName = QStringLiteral("my-data-%1.db");
const QString DamagedName = QStringLiteral("my-data-damaged-%1.db");
// SQLite keeps an unfinished change next to the file, under this name.
const QString Journal = QStringLiteral("-journal");

std::filesystem::path toPath(const QString &file)
{
    return QFileInfo(file).filesystemFilePath();
}

std::string now()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
}

// Returns what went wrong, or nothing. The old file stays until the new one is
// complete.
QString writeFile(const QString &path, const std::string &text)
{
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.setPermissions(OwnerOnly)
        && file.write(text.data(), qint64(text.size())) == qint64(text.size()) && file.commit())
        return {};
    return file.errorString();
}

std::optional<Library> readLibrary(const QString &path)
{
    QFile file(path);
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    return Library::read({bytes.constData(), size_t(bytes.size())});
}

constexpr const char *StillOpen = "open"; // see StoredRecord::until

// What is noted about a record besides its time and value.
Json noted(const Record &record, bool aboutDay, const Json &old)
{
    // Each name once: setting one again would add it a second time.
    Json more = old.except({"here", "aboutDay", "health"});
    if (record.here || old["here"].type() != Json::Null)
        more.set("here", record.here);
    if (aboutDay || old["aboutDay"].type() != Json::Null)
        more.set("aboutDay", aboutDay); // see DataSet::aboutDay
    if (!record.health)
        return more;
    Json health = Json::object();
    health.set("id", record.health->id);
    health.set("version", record.health->version);
    health.set("offset", record.health->offset);
    health.set("saved", record.health->saved);
    health.addMissing(old["health"]);
    more.set("health", std::move(health));
    return more;
}

Record recordFrom(const StoredRecord &stored, std::int64_t id)
{
    Record record{stored.when, stored.value, stored.more["here"].toBool(), id};
    if (const Json &health = stored.more["health"]; !health["id"].toText().empty())
        record.health = HealthLink{health["id"].toText(), int(health["version"].toNumber(1)),
                                   int(health["offset"].toNumber()), health["saved"].toBool()};
    return record;
}

bool same(const std::optional<HealthLink> &a, const std::optional<HealthLink> &b)
{
    return a.has_value() == b.has_value()
        && (!a || (a->id == b->id && a->version == b->version && a->offset == b->offset && a->saved == b->saved));
}

bool same(const Record &a, const Record &b)
{
    return same(a.health, b.health) && a.id == b.id && a.when == b.when && a.here == b.here && a.text == b.text;
}

bool same(const std::vector<Record> &a, const std::vector<Record> &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](const Record &x, const Record &y) { return same(x, y); });
}

std::string described(const DataSet &set)
{
    return set.reading.name + '\n' + set.source + '\n' + set.onlyIn + '\n' + factsOf(set).write();
}
}

ProjectStore::ProjectStore(const QString &folder)
    : m_folder(QDir(folder).filePath(QStringLiteral("my-data")))
    , m_file(m_folder.filePath(QStringLiteral("my-data.db")))
{
    const bool isNew = !QFile::exists(m_file);
    m_folder.mkpath(QStringLiteral("."));
    open();
    if (!isOpen())
        return;
    // Versions from before My data had a file for each project.
    const QDir old(QDir(folder).filePath(QStringLiteral("projects")));
    if (isNew && !old.entryList({QStringLiteral("*.json")}, QDir::Files).isEmpty())
        m_notice = tr("This version keeps your data in a new way, and starts empty. The projects from "
                      "before are not opened or changed. Their files are still in %1.")
                       .arg(QDir::toNativeSeparators(old.path()));
    if (isNew)
        m_copied = QDate::currentDate(); // there is nothing to copy yet
    else
        copyForToday();
    loadAll();
}

void ProjectStore::open()
{
    Store::Problem problem = Store::Problem::None;
    m_store = Store::open(toPath(m_file), problem);
    m_copyToUse = {};
    const QString place = QDir::toNativeSeparators(m_file);
    switch (problem) {
    case Store::Problem::None:
        m_notice.clear();
        return;
    case Store::Problem::CantOpen:
        m_notice = tr("Your data could not be opened, so nothing can be saved now. Check that this device has "
                      "free space, then start the app again. Your data is in %1, and was not changed.").arg(place);
        return;
    case Store::Problem::Newer:
        m_notice = tr("A newer version of the app saved your data, and this one could misread it. Nothing was "
                      "changed. Install the newest version to open it. Your data is in %1.").arg(place);
        return;
    case Store::Problem::NotOurs:
        m_notice = tr("The file where your data should be was made by something else, so it was left as it is. "
                      "Move it away, then start the app again. It is %1.").arg(place);
        return;
    case Store::Problem::Damaged:
        break;
    }
    for (const QString &copy : copies()) {
        Store::Problem ofCopy = Store::Problem::None;
        if (!Store::open(toPath(copy), ofCopy))
            continue;
        m_copyToUse = QDate::fromString(QFileInfo(copy).completeBaseName().right(10), Qt::ISODate);
        m_notice = tr("The file with your data is damaged, so it was not opened. The app has a good copy from %1. "
                      "What was added or changed after that is not in it. The damaged file is kept.")
                       .arg(QLocale().toString(m_copyToUse, QLocale::LongFormat));
        return;
    }
    m_notice = tr("The file with your data is damaged, so it was not opened or changed, and there is no copy of it. "
                  "It is %1. If you have a backup of this device, put the file from there in its place.").arg(place);
}

QString ProjectStore::useCopy()
{
    if (isOpen() || !m_copyToUse.isValid())
        return {};
    const QString copy = m_folder.filePath(QStringLiteral("copies/") + CopyName.arg(m_copyToUse.toString(Qt::ISODate)));
    const QString aside = m_folder.filePath(
        DamagedName.arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
    // An unfinished change belongs to the damaged file, and would spoil the copy.
    const bool hadJournal = QFile::exists(m_file + Journal);
    if (hadJournal && !QFile::rename(m_file + Journal, aside + Journal))
        return tr("The damaged file could not be put aside. Nothing was changed.");
    if (!QFile::rename(m_file, aside) || !QFile::copy(copy, m_file)) {
        if (!QFile::exists(m_file))
            QFile::rename(aside, m_file);
        if (hadJournal)
            QFile::rename(aside + Journal, m_file + Journal);
        return tr("The copy could not be used. Check that this device has free space, then try again. "
                  "Nothing was changed.");
    }
    open();
    loadAll();
    return {};
}

QStringList ProjectStore::copies() const
{
    const QDir folder(m_folder.filePath(QStringLiteral("copies")));
    QStringList paths;
    for (const QString &name : folder.entryList({CopyName.arg(QStringLiteral("*-*-*"))}, QDir::Files,
                                                QDir::Name | QDir::Reversed))
        paths.append(folder.filePath(name));
    return paths;
}

void ProjectStore::copyForToday()
{
    const QDate today = QDate::currentDate();
    if (!isOpen() || m_copied == today)
        return;
    m_copied = today;
    m_folder.mkpath(QStringLiteral("copies"));
    const QString path = m_folder.filePath(QStringLiteral("copies/") + CopyName.arg(today.toString(Qt::ISODate)));
    // If this fails, the older copies stay, and the next day has another chance.
    if (QFile::exists(path))
        return;
    if (!m_store->copyTo(toPath(path))) {
        m_notice = tr("The app could not make today's safety copy of your data. Your data itself is fine. Check that this "
                      "device has free space.");
        return;
    }
    const QStringList all = copies();
    for (int i = MostCopies; i < all.size(); ++i)
        QFile::remove(all[i]);
}

void ProjectStore::loadAll()
{
    m_projects.clear();
    if (!isOpen())
        return;
    const auto deleted = m_store->projects(true);
    const std::string longAgo =
        QDateTime::currentDateTimeUtc().addDays(-DaysToComeBack).toString(Qt::ISODate).toStdString();
    for (const StoredProject &project : deleted.value_or(std::vector<StoredProject>())) {
        if (project.deleted < longAgo)
            m_store->eraseProject(project.id);
    }

    int unreadable = 0;
    std::map<std::string, std::optional<DataSet>> known;
    std::map<std::string, Memory> memories;
    const auto stored = m_store->projects();
    for (const StoredProject &one : stored.value_or(std::vector<StoredProject>())) {
        auto project = Project::from(one.id, one.name, one.settings);
        const auto uses = m_store->uses(one.id);
        bool isWhole = project && uses;
        for (const Use &use : isWhole ? *uses : std::vector<Use>()) {
            if (!known.count(use.data) && !memories.count(use.data)) {
                if (const auto memory = readMemory(use.data))
                    memories.emplace(use.data, *memory);
                else
                    known[use.data] = read(use.data);
            }
            if (const auto memory = memories.find(use.data); memory != memories.end()) {
                project->memories.push_back(memory->second);
                readUse(project->memories.back(), use.settings);
                continue;
            }
            const auto &set = known[use.data];
            isWhole = isWhole && set;
            if (set) {
                project->dataSets.push_back(*set);
                readUse(project->dataSets.back(), use.settings);
            }
        }
        if (isWhole) {
            workOut(*project);
            m_projects.append(std::move(*project));
        }
        else
            ++unreadable;
    }
    std::sort(m_projects.begin(), m_projects.end(),
              [](const Project &a, const Project &b) { return a.created < b.created; });
    if (!stored)
        m_notice = tr("Your projects could not be read. Nothing was changed. Start the app again.");
    else if (unreadable)
        m_notice = tr("%1 projects could not be opened, and were left as they are. A newer version of the app may "
                      "have saved them.").arg(unreadable);
}

void ProjectStore::workOut(Project &project) const
{
    for (const Json &own : project.recipes) {
        // One that this app can't follow is kept, and the built-in one counts until it can.
        std::vector<RecipeMistake> mistakes;
        const auto recipe = Recipe::read(own.write(), mistakes);
        for (DataSet &set : project.dataSets) {
            if (recipe && set.source == recipe->source)
                basset::workOut(set, m_store->pieces(set.id).value_or(std::vector<Piece>()),
                                m_store->piecesUntil(set.id), *recipe, healthRecipe());
        }
    }
}

std::optional<DataSet> ProjectStore::read(const std::string &data) const
{
    const auto stored = isOpen() ? m_store->data(data) : std::nullopt;
    const auto records = stored ? m_store->records(data) : std::nullopt;
    const auto earlier = records ? m_store->earlier(data) : std::nullopt;
    DataSet set;
    if (!earlier || isMemory(stored->facts) || !readFacts(set, stored->facts))
        return std::nullopt;
    set.id = stored->id;
    set.reading.name = stored->name;
    set.source = stored->source;
    set.onlyIn = stored->onlyIn;
    set.records.reserve(records->size());
    for (const StoredRecord &record : *records) {
        set.records.push_back(recordFrom(record, record.id));
        if (record.more["aboutDay"].toBool() && (set.aboutDay.empty() || !(set.aboutDay.back() == record.when)))
            set.aboutDay.push_back(record.when);
    }
    for (const EarlierRecord &change : *earlier) {
        if (change.how != Change::Undone)
            set.replaced.push_back(recordFrom(change.was, change.id));
    }
    follow(healthRecipe(), set);
    return set;
}

std::optional<Memory> ProjectStore::readMemory(const std::string &id) const
{
    const auto stored = isOpen() ? m_store->data(id) : std::nullopt;
    if (!stored || !isMemory(stored->facts))
        return std::nullopt;
    const auto records = m_store->records(id);
    const auto earlier = records && records->empty() ? m_store->earlier(id) : std::nullopt;
    if (!records || (records->empty() && (!earlier || earlier->empty())))
        return std::nullopt;
    const StoredRecord &record = records->empty() ? earlier->back().was : records->front();
    Memory memory;
    memory.id = stored->id;
    memory.text = record.value;
    memory.first = record.when.day;
    memory.last = record.until.value_or(record.when).day;
    memory.stillGoing = record.status == StillOpen;
    memory.onlyIn = stored->onlyIn;
    memory.deleted = records->empty();
    memory.record = record.id;
    readFacts(memory, stored->facts);
    return memory;
}

const Project *ProjectStore::find(const QString &id) const
{
    const auto it = std::find_if(m_projects.begin(), m_projects.end(),
                                 [&](const Project &project) { return toQt(project.id) == id; });
    return it == m_projects.end() ? nullptr : &*it;
}

QString ProjectStore::saveProblem(const QString &error)
{
    return tr("This could not be saved (%1). Check that this device has free space, then try again.").arg(error);
}

QString ProjectStore::notSaved() const
{
    if (!isOpen())
        return tr("Your data could not be opened, so nothing can be saved. The list of projects says why.");
    return tr("The project could not be saved (%1). Check that this device has free space, then try "
              "again. What was saved before is unchanged.").arg(toQt(m_store->lastError()));
}

QString ProjectStore::save(const Project &project, const QString &imported)
{
    copyForToday();
    Touched touched;
    if (!isOpen() || !m_store->change([&] { return write(project, imported, touched); }))
        return notSaved();
    const auto old = std::find_if(m_projects.begin(), m_projects.end(),
                                  [&](const Project &other) { return other.id == project.id; });
    const auto recipes = [](const Project &one) { return one.settings()["recipes"].write(); };
    if (old != m_projects.end() ? recipes(*old) != recipes(project) : !project.recipes.empty()) {
        for (const DataSet &set : project.dataSets)
            touched.insert(set.id);
    }
    if (old == m_projects.end())
        m_projects.append(project);
    else
        *old = Project(project); // it can be the same one
    bringUpToDate(touched);
    return {};
}

bool ProjectStore::write(const Project &project, const QString &imported, Touched &touched)
{
    if (!m_store->save(StoredProject{project.id, project.name, project.settings()}))
        return false;
    const Project *before = find(toQt(project.id));
    std::int64_t import = 0;
    for (const DataSet &set : project.dataSets) {
        const DataSet *old = before ? before->find(set.id) : nullptr;
        const std::optional<DataSet> known = old ? std::nullopt : read(set.id); // chosen from My data
        if (known)
            old = &*known;
        if (!old || described(*old) != described(set)) {
            const auto stored = m_store->data(set.id);
            const Json facts = factsOf(set, stored ? stored->facts : Json());
            if (!m_store->save(StoredData{set.id, set.reading.name, set.source, set.onlyIn, facts}))
                return false;
            if (stored && facts["kind"].toText() != stored->facts["kind"].toText()
                && !startAnew(set.id, set.reading, project.id))
                return false;
            touched.insert(set.id);
        }
        const bool sameRecords = old && same(old->records, set.records) && same(old->replaced, set.replaced)
            && old->aboutDay == set.aboutDay;
        if (!sameRecords) {
            if (!writeRecords(old, set, imported, import))
                return false;
            touched.insert(set.id);
        }
    }
    for (const Memory &memory : project.memories) {
        if (!writeMemory(memory, before, touched))
            return false;
    }
    return m_store->setUses(project.id, usesOf(project));
}

std::vector<Use> ProjectStore::usesOf(const Project &project)
{
    std::vector<Use> uses;
    for (const DataSet &set : project.dataSets)
        uses.push_back({set.id, useOf(set)});
    for (const Memory &memory : project.memories)
        uses.push_back({memory.id, useOf(memory)});
    return uses;
}

bool ProjectStore::writeMemory(const Memory &memory, const Project *before, Touched &touched)
{
    const Memory *mine = before ? before->findMemory(memory.id) : nullptr;
    const auto old = mine ? std::optional(*mine) : readMemory(memory.id);
    const Json facts = factsOf(memory);
    if (!old || old->text != memory.text || old->onlyIn != memory.onlyIn || factsOf(*old).write() != facts.write()) {
        if (!m_store->save(StoredData{memory.id, memory.text, {}, memory.onlyIn, facts}))
            return false;
        touched.insert(memory.id);
    }
    if (old && old->deleted == memory.deleted && old->text == memory.text && old->first == memory.first
        && old->last == memory.last && old->stillGoing == memory.stillGoing)
        return true;
    touched.insert(memory.id);
    if (!m_store->holdsMemories())
        return false;
    if (old && memory.deleted)
        return old->deleted || m_store->remove(old->record);
    if (old && old->deleted && !m_store->bringBack(old->record))
        return false;
    auto record = old ? m_store->record(old->record) : std::optional(StoredRecord());
    if (!record)
        return false;
    record->when = {memory.first};
    record->until = When{memory.last};
    record->status = memory.stillGoing ? StillOpen : "";
    record->value = memory.text;
    return old ? m_store->correct(*record) : m_store->add(memory.id, {*record});
}

QString ProjectStore::bringBackMemory(const QString &id)
{
    copyForToday();
    const auto memory = readMemory(id.toStdString());
    if (!memory || !memory->deleted)
        return {};
    if (!m_store->bringBack(memory->record))
        return notSaved();
    bringUpToDate({memory->id});
    return {};
}

bool ProjectStore::startAnew(const std::string &data, const Reading &reading, const std::string &except)
{
    const auto projects = m_store->usedBy(data);
    if (!projects)
        return false;
    DataSet as;
    as.reading.combine = reading.combine;
    for (const StoredProject &project : *projects) {
        auto uses = m_store->uses(project.id);
        if (!uses)
            return false;
        for (Use &use : *uses) {
            if (use.data != data || project.id == except)
                continue;
            Json settings = useOf(as);
            settings.addMissing(use.settings.except({"yes"}));
            use.settings = std::move(settings);
        }
        if (project.id != except && !m_store->setUses(project.id, *uses))
            return false;
    }
    return true;
}

bool ProjectStore::writeRecords(const DataSet *old, const DataSet &set, const QString &imported, std::int64_t &import)
{
    std::map<std::int64_t, const Record *> gone; // until they turn up
    std::set<std::int64_t> changes;
    if (old) {
        for (const Record &record : old->records)
            gone[record.id] = &record;
        for (const Record &record : old->replaced)
            changes.insert(record.id);
    }
    // What is new among the replaced values says why a record changed or went away.
    std::map<std::pair<When, std::string>, std::vector<const Record *>> gaveWay;
    for (const Record &record : set.replaced) {
        if (record.id == 0)
            gaveWay[{record.when, record.text}].push_back(&record);
        changes.erase(record.id);
    }
    const auto because = [&](const Record &was, Change how) {
        const auto it = gaveWay.find({was.when, was.text});
        if (it == gaveWay.end() || it->second.empty())
            return Change::Undone; // the user took it back at once
        it->second.pop_back();
        return how;
    };
    for (const std::int64_t change : changes) {
        if (!m_store->takeBack(change))
            return false;
    }

    const std::set<When> aboutDay(set.aboutDay.begin(), set.aboutDay.end());
    const bool sameDays = old && old->aboutDay == set.aboutDay;
    const auto importOf = [&](const Record &record) {
        if (!import && !record.here && !imported.isEmpty())
            import = m_store->addImport(imported.toStdString(), now());
        return record.here ? 0 : import;
    };
    std::vector<StoredRecord> fresh;
    for (const Record &record : set.records) {
        const bool isAboutDay = aboutDay.count(record.when) > 0;
        if (record.id == 0) {
            StoredRecord added;
            added.when = record.when;
            added.value = record.text;
            added.import = importOf(record);
            added.more = noted(record, isAboutDay, Json::object());
            fresh.push_back(std::move(added));
            continue;
        }
        const auto before = gone.find(record.id);
        const Record *was = before == gone.end() ? nullptr : before->second;
        if (was)
            gone.erase(before);
        else if (!m_store->bringBack(record.id))
            return false;
        if (was && sameDays && same(*was, record))
            continue;
        auto stored = m_store->record(record.id);
        if (!stored)
            return false;
        stored->more = noted(record, isAboutDay, stored->more);
        if (stored->when == record.when && stored->value == record.text) {
            if (!m_store->mark(record.id, stored->more))
                return false;
            continue;
        }
        const Change how = because({stored->when, stored->value}, Change::Corrected);
        stored->when = record.when;
        stored->value = record.text;
        if (!record.here && !imported.isEmpty())
            stored->import = importOf(record);
        if (!m_store->correct(*stored, how))
            return false;
    }
    for (const auto &[id, record] : gone) {
        if (!m_store->remove(id, because(*record, Change::Deleted)))
            return false;
    }
    for (const auto &[what, rest] : gaveWay) {
        for (const Record *record : rest) {
            StoredRecord never;
            never.when = record->when;
            never.value = record->text;
            never.more = noted(*record, false, Json::object());
            if (!m_store->decline(set.id, never))
                return false;
        }
    }
    return fresh.empty() || m_store->add(set.id, fresh);
}

QString ProjectStore::markInHealth(const std::map<std::string, int> &versions)
{
    Touched touched;
    const bool done = isOpen() && m_store->change([&] {
        for (const Held &held : this->held()) {
            const auto records = held.source == QStringLiteral("Apple Health") ? m_store->records(held.id.toStdString()) : std::nullopt;
            for (const StoredRecord &stored : records.value_or(std::vector<StoredRecord>())) {
                Record record = recordFrom(stored, stored.id);
                const auto it = record.health ? versions.find(record.health->id) : versions.end();
                if (it == versions.end() || it->second != record.health->version)
                    continue; // it was changed in the meantime
                record.health->saved = true;
                if (!m_store->mark(stored.id, noted(record, stored.more["aboutDay"].toBool(), stored.more)))
                    return false;
                touched.insert(held.id.toStdString());
            }
        }
        return true;
    });
    if (!done)
        return notSaved();
    bringUpToDate(touched);
    return {};
}

bool ProjectStore::keepPieces(const QString &project, const std::map<std::string, std::vector<Piece>> &pieces, Day until)
{
    const Project *held = find(project);
    if (!isOpen() || !held)
        return false;
    copyForToday();
    const bool kept = m_store->change([&] {
        return std::all_of(held->dataSets.begin(), held->dataSets.end(), [&](const DataSet &set) {
            const auto own = set.source == healthRecipe().source ? pieces.find(set.column) : pieces.end();
            return own == pieces.end() || m_store->keepPieces(set.id, own->second, until);
        });
    });
    if (!kept) // so that it shows if it keeps failing
        logRejected(toQt(healthRecipe().source), {QStringLiteral("smaller pieces: ") + toQt(m_store->lastError())});
    Touched touched;
    for (const DataSet &set : held->dataSets) {
        if (kept && pieces.count(set.column) && set.source == healthRecipe().source)
            touched.insert(set.id);
    }
    bringUpToDate(touched);
    return kept;
}

void ProjectStore::bringUpToDate(const Touched &touched)
{
    for (const std::string &data : touched) {
        if (const auto memory = readMemory(data)) {
            for (Project &project : m_projects) {
                for (Memory &mine : project.memories) {
                    if (mine.id != data)
                        continue;
                    const Json use = useOf(mine);
                    mine = *memory;
                    readUse(mine, use);
                }
            }
            continue;
        }
        const auto set = read(data);
        for (Project &project : m_projects) {
            const auto mine = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                           [&](const DataSet &other) { return other.id == data; });
            const auto uses = set && mine != project.dataSets.end() ? m_store->uses(project.id) : std::nullopt;
            for (const Use &use : uses.value_or(std::vector<Use>())) {
                if (use.data != data)
                    continue;
                *mine = *set;
                readUse(*mine, use.settings);
            }
        }
    }
    for (Project &project : m_projects) {
        if (std::any_of(touched.begin(), touched.end(), [&](const std::string &data) { return project.find(data); }))
            workOut(project);
    }
}

QString ProjectStore::saveJoined(const Project &project, const std::string &kept, const std::string &joined)
{
    copyForToday();
    std::vector<Project> changed{project};
    const auto takesPlace = [&](Project &other, const DataSet &set) {
        std::vector<ChartItem> layers;
        for (const ChartItem &item : other.layers) {
            const ChartItem now = item == ChartItem(joined) ? ChartItem(kept) : item;
            if (std::find(layers.begin(), layers.end(), now) == layers.end())
                layers.push_back(now);
        }
        other.layers = std::move(layers);
        if (other.mainSet == joined)
            other.mainSet = kept;
        const auto place = std::find_if(other.dataSets.begin(), other.dataSets.end(),
                                        [&](const DataSet &set) { return set.id == joined; });
        if (const DataSet *there = other.find(kept)) {
            other.dataSets[size_t(there - other.dataSets.data())] = set;
            other.dataSets.erase(place);
        } else {
            *place = set;
        }
    };
    Touched touched{kept};
    const bool done = isOpen() && m_store->change([&] {
        if (!write(project, {}, touched))
            return false;
        // Its records have ids by now.
        auto now = read(kept);
        if (!now)
            return false;
        readUse(*now, useOf(*project.find(kept)));
        for (const Project &other : m_projects) {
            if (other.id == project.id || !other.find(joined))
                continue;
            Project next = other;
            takesPlace(next, *now);
            if (!m_store->save(StoredProject{next.id, next.name, next.settings()}))
                return false;
            if (!m_store->setUses(next.id, usesOf(next)))
                return false;
            changed.push_back(std::move(next));
        }
        // Projects that were deleted and can come back.
        const auto rest = m_store->usedBy(joined);
        for (const StoredProject &other : rest.value_or(std::vector<StoredProject>())) {
            auto uses = m_store->uses(other.id);
            if (!uses)
                return false;
            const bool hasBoth = std::any_of(uses->begin(), uses->end(), [&](const Use &use) { return use.data == kept; });
            std::vector<Use> next;
            for (Use &use : *uses) {
                if (use.data == joined && hasBoth)
                    continue;
                next.push_back({use.data == joined ? kept : use.data, std::move(use.settings)});
            }
            if (!m_store->setUses(other.id, next))
                return false;
        }
        // What is remembered about the same thing is about the one that stays.
        const auto all = m_store->allData();
        for (StoredData data : all.value_or(std::vector<StoredData>())) {
            auto memory = isMemory(data.facts) ? readMemory(data.id) : std::nullopt;
            if (!memory || memory->about != joined)
                continue;
            memory->about = kept;
            data.facts = factsOf(*memory);
            if (!m_store->save(data))
                return false;
            touched.insert(data.id);
        }
        // Doses are all that is joined, and they have no pieces. Those of anything else would
        // have to move to the kept one first.
        return rest && all && m_store->erase(joined);
    });
    if (!done)
        return notSaved();
    for (const Project &one : changed)
        *std::find_if(m_projects.begin(), m_projects.end(), [&](const Project &other) { return other.id == one.id; }) = one;
    bringUpToDate(touched);
    return {};
}

QString ProjectStore::remove(const QString &id)
{
    copyForToday();
    if (!isOpen() || !m_store->removeProject(id.toStdString(), now()))
        return tr("The project could not be deleted. Nothing was changed.");
    m_projects.removeIf([&](const Project &project) { return toQt(project.id) == id; });
    return {};
}

QString ProjectStore::bringBack(const QString &id, const QString &name)
{
    const auto deleted = isOpen() ? m_store->projects(true) : std::nullopt;
    for (StoredProject project : deleted.value_or(std::vector<StoredProject>())) {
        if (toQt(project.id) != id)
            continue;
        project.name = name.toStdString();
        if (!m_store->change([&] { return m_store->save(project) && m_store->restoreProject(project.id); }))
            return notSaved();
        loadAll();
        return {};
    }
    return tr("This project can't come back anymore.");
}

QList<ProjectStore::Deleted> ProjectStore::deletedProjects() const
{
    QList<Deleted> all;
    const auto deleted = isOpen() ? m_store->projects(true) : std::nullopt;
    for (const StoredProject &project : deleted.value_or(std::vector<StoredProject>()))
        all.append({toQt(project.id), toQt(project.name),
                    QDateTime::fromString(toQt(project.deleted), Qt::ISODate).toLocalTime().date()});
    return all;
}

ProjectStore::Held ProjectStore::heldFrom(const StoredData &data) const
{
    Held held{toQt(data.id), toQt(data.name), toQt(data.source), m_store->summary(data.id).value_or(Summary()),
              {}, {}, toQt(data.onlyIn), readMemory(data.id)};
    if (DataSet set; !held.memory && readFacts(set, data.facts))
        held.reading = set.reading;
    for (const StoredProject &project : m_store->usedBy(data.id).value_or(std::vector<StoredProject>()))
        (project.deleted.empty() ? held.projects : held.deletedProjects).append(toQt(project.name));
    return held;
}

QList<ProjectStore::Held> ProjectStore::held() const
{
    QList<Held> all;
    const auto data = isOpen() ? m_store->allData() : std::nullopt;
    for (const StoredData &one : data.value_or(std::vector<StoredData>()))
        all.append(heldFrom(one));
    return all;
}

QList<ProjectStore::Held> ProjectStore::heldFor(const Project &project) const
{
    QList<Held> all;
    const auto data = isOpen() ? m_store->dataFor(project.id) : std::nullopt;
    for (const StoredData &one : data.value_or(std::vector<StoredData>())) {
        if (project.find(one.id) || project.findMemory(one.id))
            continue;
        if (Held held = heldFrom(one); !held.memory || !held.memory->deleted)
            all.append(std::move(held));
    }
    return all;
}

std::optional<ProjectStore::Held> ProjectStore::held(const std::string &data) const
{
    const auto stored = isOpen() ? m_store->data(data) : std::nullopt;
    return stored ? std::optional(heldFrom(*stored)) : std::nullopt;
}

QString ProjectStore::shareWithAll(const QString &data)
{
    copyForToday();
    auto stored = isOpen() ? m_store->data(data.toStdString()) : std::nullopt;
    if (stored)
        stored->onlyIn.clear();
    if (!stored || !m_store->save(*stored))
        return notSaved();
    bringUpToDate({stored->id});
    return {};
}

QString ProjectStore::erase(const QString &data, QStringList *left)
{
    const std::string id = data.toStdString();
    std::vector<std::filesystem::path> files;
    for (const QString &copy : copies())
        files.push_back(toPath(copy));
    const QDir folder = m_folder;
    for (const QString &name : folder.entryList({DamagedName.arg(QStringLiteral("*"))}, QDir::Files))
        files.push_back(toPath(folder.filePath(name)));
    const auto failed = isOpen() ? m_store->eraseEverywhere(id, files) : std::nullopt;
    if (!failed)
        return tr("This could not be deleted. Nothing was changed.");
    for (const auto &file : *failed) {
        // A copy that can't be opened is of no use, and may still hold the data.
        const QString path = QDir::fromNativeSeparators(QString::fromStdU16String(file.u16string()));
        if (!copies().contains(path) || !QFile::remove(path))
            left->append(QDir::toNativeSeparators(path));
    }
    for (Project &project : m_projects) {
        const auto set = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                      [&](const DataSet &other) { return other.id == id; });
        if (set != project.dataSets.end())
            project.dataSets.erase(set);
        project.memories.erase(std::remove_if(project.memories.begin(), project.memories.end(),
                                              [&](const Memory &memory) { return memory.id == id; }), project.memories.end());
        project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), ChartItem(id)), project.layers.end());
        if (project.mainSet == id)
            project.mainSet.clear();
    }
    return {};
}

QString ProjectStore::libraryPath() const
{
    return m_folder.filePath(QStringLiteral("library.json"));
}

Library ProjectStore::loadLibrary(QString *problem)
{
    if (!QFile::exists(libraryPath()))
        return {};
    if (auto library = readLibrary(libraryPath()))
        return *library;
    m_libraryUnread = true;
    *problem = tr(
        "Your folders and favorites could not be read, so the projects are listed without them. "
        "Every project is still here. A newer version of the app may have saved them. The file is "
        "library.json in %1, and the app copies it before saving a new one.")
        .arg(QDir::toNativeSeparators(m_folder.path()));
    return {};
}

QString ProjectStore::saveLibrary(const Library &library)
{
    m_folder.mkpath(QStringLiteral("."));
    const QString path = libraryPath();
    if (QFile::exists(path) && (m_libraryUnread || !readLibrary(path))) {
        QFile old(path);
        const QString copy = m_folder.filePath(QStringLiteral("library-%1.json")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
        if (!old.copy(copy))
            return saveProblem(old.errorString());
        m_libraryUnread = false;
    }
    const QString error = writeFile(path, library.write());
    return error.isEmpty() ? QString() : saveProblem(error);
}

void ProjectStore::logRejected(const QString &fileName, const QStringList &reasons) const
{
    m_folder.mkpath(QStringLiteral("."));
    const QString path = m_folder.filePath(QStringLiteral("import-log.txt"));
    if (QFileInfo(path).size() > LogLimit) {
        QFile::remove(path + QStringLiteral(".old"));
        QFile::rename(path, path + QStringLiteral(".old"));
    }
    QFile file(path);
    if (!file.open(QIODevice::Append | QIODevice::Text))
        return;
    file.setPermissions(OwnerOnly);
    QString entry = QStringLiteral("%1  %2  not imported, problems: %3\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODate), fileName).arg(reasons.size());
    for (const QString &reason : reasons)
        entry += QStringLiteral("    ") + reason + u'\n';
    file.write(entry.toUtf8());
}
