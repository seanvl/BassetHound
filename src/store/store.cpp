// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "store.h"

#include <sqlite3.h>

#include <fstream>
#include <set>
#include <system_error>

namespace basset {
namespace {
// Says that the file is one of ours: "Bass" in ASCII.
constexpr int ApplicationId = 0x42617373;
// Raise it when an older app could misread the database. An added column or table is no
// reason, because an older app leaves those alone. A database has the lowest one that fits what
// is in it, so an older app can open it until there is something it can't handle.
constexpr int FirstFormat = 1;
constexpr int WithPieces = 2; // an older app can't delete data that has pieces
constexpr int WithMemories = 3; // it would show what is from memory as a note, without saying so
constexpr int Format = WithMemories;

constexpr const char *Tables = R"(
CREATE TABLE data(
    id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, source TEXT NOT NULL,
    only_in TEXT NOT NULL, facts TEXT NOT NULL);
CREATE TABLE imports(
    id INTEGER PRIMARY KEY AUTOINCREMENT, source TEXT NOT NULL, time TEXT NOT NULL, more TEXT NOT NULL);
CREATE TABLE records(
    id INTEGER PRIMARY KEY AUTOINCREMENT, data TEXT NOT NULL REFERENCES data(id),
    day INTEGER NOT NULL, time INTEGER NOT NULL, end_day INTEGER, end_time INTEGER, zone INTEGER,
    value TEXT NOT NULL, status TEXT NOT NULL, source_id TEXT, import INTEGER REFERENCES imports(id),
    row INTEGER, more TEXT NOT NULL);
CREATE INDEX records_by_time ON records(data, day, time, id);
CREATE UNIQUE INDEX records_by_source ON records(data, source_id) WHERE source_id IS NOT NULL;
CREATE INDEX records_by_import ON records(import);
CREATE TABLE earlier(
    change INTEGER PRIMARY KEY AUTOINCREMENT, how INTEGER NOT NULL, id INTEGER NOT NULL,
    data TEXT NOT NULL REFERENCES data(id),
    day INTEGER NOT NULL, time INTEGER NOT NULL, end_day INTEGER, end_time INTEGER, zone INTEGER,
    value TEXT NOT NULL, status TEXT NOT NULL, source_id TEXT, import INTEGER REFERENCES imports(id),
    row INTEGER, more TEXT NOT NULL);
CREATE INDEX earlier_by_data ON earlier(data, change);
CREATE INDEX earlier_by_record ON earlier(id);
CREATE INDEX earlier_by_import ON earlier(import);
CREATE TABLE projects(
    id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, deleted TEXT NOT NULL DEFAULT '',
    settings TEXT NOT NULL);
CREATE TABLE uses(
    project TEXT NOT NULL REFERENCES projects(id), data TEXT NOT NULL REFERENCES data(id),
    place INTEGER NOT NULL, settings TEXT NOT NULL, PRIMARY KEY(project, data));
CREATE INDEX uses_by_data ON uses(data);
)";

constexpr const char *PieceTables = R"(
CREATE TABLE pieces(
    id INTEGER PRIMARY KEY, data TEXT NOT NULL REFERENCES data(id), start INTEGER NOT NULL,
    length INTEGER NOT NULL, zone INTEGER NOT NULL, value TEXT NOT NULL, gone INTEGER);
CREATE INDEX pieces_by_time ON pieces(data, start);
CREATE TABLE pieces_until(data TEXT PRIMARY KEY NOT NULL REFERENCES data(id), day INTEGER NOT NULL);
)";

#define RECORD_COLUMNS "id, day, time, end_day, end_time, zone, value, status, source_id, import, row, more"
}

// One SQL command. Values are always bound, never written into its text.
class Store::Statement
{
public:
    Statement(const Store &store, const char *sql)
        : m_store(store)
    {
        m_good = sqlite3_prepare_v2(store.m_db, sql, -1, &m_statement, nullptr) == SQLITE_OK;
        if (!m_good)
            store.fail(sqlite3_errmsg(store.m_db));
    }
    ~Statement() { sqlite3_finalize(m_statement); }
    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;

    Statement &with(const std::string &text)
    {
        return checked(sqlite3_bind_text64(m_statement, ++m_bound, text.data(), text.size(),
                                           SQLITE_TRANSIENT, SQLITE_UTF8));
    }
    Statement &with(std::int64_t number) { return checked(sqlite3_bind_int64(m_statement, ++m_bound, number)); }
    Statement &with(const std::optional<int> &number)
    {
        return number ? with(std::int64_t(*number)) : checked(sqlite3_bind_null(m_statement, ++m_bound));
    }
    // An empty text or a 0 becomes "nothing".
    Statement &withOptional(const std::string &text)
    {
        return text.empty() ? checked(sqlite3_bind_null(m_statement, ++m_bound)) : with(text);
    }
    Statement &withOptional(std::int64_t number)
    {
        return number ? with(number) : checked(sqlite3_bind_null(m_statement, ++m_bound));
    }

    // Goes to the next row. False at the end, and also when something is wrong.
    bool next()
    {
        if (!m_good)
            return false;
        const int result = sqlite3_step(m_statement);
        if (result != SQLITE_ROW && result != SQLITE_DONE)
            checked(result);
        return result == SQLITE_ROW;
    }
    // Whether everything went well so far.
    bool good() const { return m_good; }
    bool run()
    {
        next();
        return m_good;
    }

    std::string text(int column) const
    {
        const auto *bytes = reinterpret_cast<const char *>(sqlite3_column_text(m_statement, column));
        return bytes ? std::string(bytes, std::size_t(sqlite3_column_bytes(m_statement, column))) : std::string();
    }
    std::int64_t number(int column) const { return sqlite3_column_int64(m_statement, column); }
    std::optional<int> optional(int column) const
    {
        if (sqlite3_column_type(m_statement, column) == SQLITE_NULL)
            return std::nullopt;
        return sqlite3_column_int(m_statement, column);
    }
    Json json(int column)
    {
        auto json = Json::read(text(column));
        if (!json)
            m_good = m_store.fail("damaged settings");
        return json ? std::move(*json) : Json::object();
    }
    // The columns of RECORD_COLUMNS, from this one on.
    StoredRecord record(int from)
    {
        StoredRecord record;
        record.id = number(from);
        record.when = {Day(int(number(from + 1))), int(number(from + 2))};
        if (const auto day = optional(from + 3))
            record.until = When{Day(*day), optional(from + 4).value_or(When::WholeDay)};
        record.zone = optional(from + 5);
        record.value = text(from + 6);
        record.status = text(from + 7);
        record.sourceId = text(from + 8);
        record.import = number(from + 9);
        record.row = optional(from + 10);
        record.more = json(from + 11);
        return record;
    }
    Statement &with(const StoredRecord &record)
    {
        withOptional(record.id).with(std::int64_t(record.when.day.number())).with(std::int64_t(record.when.milliseconds));
        with(record.until ? std::optional<int>(record.until->day.number()) : std::nullopt);
        with(record.until ? std::optional<int>(record.until->milliseconds) : std::nullopt);
        return with(record.zone).with(record.value).with(record.status).withOptional(record.sourceId)
            .withOptional(record.import).with(record.row).with(record.more.write());
    }

private:
    Statement &checked(int result)
    {
        if (m_good && result != SQLITE_OK)
            m_good = m_store.fail(sqlite3_errmsg(m_store.m_db));
        return *this;
    }

    const Store &m_store;
    sqlite3_stmt *m_statement = nullptr;
    int m_bound = 0;
    bool m_good = false;
};

std::unique_ptr<Store> Store::open(const std::filesystem::path &file, Problem &problem)
{
    problem = Problem::CantOpen;
    sqlite3 *db = nullptr;
    const int opened = sqlite3_open_v2(file.u8string().c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    std::unique_ptr<Store> store(new Store(db));
    if (opened != SQLITE_OK)
        return nullptr;
    sqlite3_extended_result_codes(db, 1);
    sqlite3_busy_timeout(db, 2000);

    // Nothing below writes before the file is known to be ours and whole. If the app was
    // stopped halfway through a change, the first look undoes that change.
    const auto number = [&](const char *sql) -> std::optional<std::int64_t> {
        Statement statement(*store, sql);
        return statement.next() ? std::optional(statement.number(0)) : std::nullopt;
    };
    const auto isDamage = [&] {
        const int code = sqlite3_errcode(db) & 0xff;
        return code == SQLITE_NOTADB || code == SQLITE_CORRUPT;
    };
    const auto tables = number("SELECT count(*) FROM sqlite_master");
    if (!tables) {
        if (isDamage())
            problem = Problem::Damaged;
        return nullptr;
    }
    const auto id = number("PRAGMA application_id");
    const auto format = number("PRAGMA user_version");
    if (!id || !format)
        return nullptr;
    const bool isNew = *tables == 0 && *id == 0 && *format == 0;
    if (!isNew) {
        if (*id != ApplicationId) {
            problem = Problem::NotOurs;
            return nullptr;
        }
        if (*format > Format) {
            problem = Problem::Newer;
            return nullptr;
        }
        Statement check(*store, "PRAGMA quick_check(1)");
        if (!check.next() || check.text(0) != "ok") {
            problem = Problem::Damaged;
            return nullptr;
        }
    }

    // Only the user's own account may read it, whatever the system does by default. SQLite
    // gives its temporary files the same permission.
    std::error_code error;
    std::filesystem::permissions(file, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, error);
    if (error)
        return nullptr;

    // Wait until each change is really on the disk, and write over what is deleted.
    if (!store->run("PRAGMA synchronous=FULL; PRAGMA fullfsync=ON; PRAGMA foreign_keys=ON; PRAGMA secure_delete=ON"))
        return nullptr;
    if (isNew && !store->change([&] {
            const std::string marks = "PRAGMA application_id=" + std::to_string(ApplicationId)
                + "; PRAGMA user_version=" + std::to_string(FirstFormat);
            return store->run(Tables) && store->run(marks.c_str());
        }))
        return nullptr;
    problem = Problem::None;
    return store;
}

Store::~Store()
{
    sqlite3_close(m_db);
}

bool Store::fail(const std::string &what) const
{
    m_error = what;
    return false;
}

bool Store::run(const char *sql) const
{
    return sqlite3_exec(m_db, sql, nullptr, nullptr, nullptr) == SQLITE_OK || fail(sqlite3_errmsg(m_db));
}

bool Store::change(const std::function<bool()> &steps)
{
    if (m_depth == 0) {
        m_failed = false;
        if (!run("BEGIN IMMEDIATE"))
            return false;
    }
    ++m_depth;
    if (!steps())
        m_failed = true;
    if (--m_depth > 0)
        return !m_failed;
    if (!m_failed && run("COMMIT"))
        return true;
    // A full disk can have undone it already.
    if (!sqlite3_get_autocommit(m_db)) {
        const std::string reason = m_error;
        run("ROLLBACK");
        m_error = reason;
    }
    return false;
}

bool Store::save(const StoredData &data)
{
    return change([&] {
        if (data.id.empty())
            return fail("data without an id");
        if (!data.onlyIn.empty()) {
            // It can't be kept in one project while another one uses it.
            Statement others(*this, "SELECT 1 FROM uses WHERE data=? AND project<>?");
            if (others.with(data.id).with(data.onlyIn).next())
                return fail("another project uses this data");
            if (!others.good())
                return false;
        }
        return Statement(*this, "INSERT INTO data(id, name, source, only_in, facts) VALUES(?,?,?,?,?) "
                                "ON CONFLICT(id) DO UPDATE SET name=excluded.name, source=excluded.source, "
                                "only_in=excluded.only_in, facts=excluded.facts")
            .with(data.id).with(data.name).with(data.source).with(data.onlyIn).with(data.facts.write()).run();
    });
}

std::optional<std::vector<StoredData>> Store::dataWhere(const char *condition, const std::string &value) const
{
    Statement found(*this, (std::string("SELECT id, name, source, only_in, facts FROM data WHERE ") + condition
                            + " ORDER BY name COLLATE NOCASE, id").c_str());
    found.with(value);
    std::vector<StoredData> all;
    while (found.next())
        all.push_back({found.text(0), found.text(1), found.text(2), found.text(3), found.json(4)});
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

std::optional<std::vector<StoredData>> Store::allData() const
{
    return dataWhere("?=''", {});
}

std::optional<StoredData> Store::data(const std::string &id) const
{
    auto found = dataWhere("id=?", id);
    return found && !found->empty() ? std::optional(std::move(found->front())) : std::nullopt;
}

std::optional<std::vector<StoredData>> Store::dataFor(const std::string &project) const
{
    return dataWhere("only_in='' OR only_in=?", project);
}

std::optional<std::vector<StoredProject>> Store::usedBy(const std::string &data) const
{
    Statement found(*this, "SELECT p.id, p.name, p.settings, p.deleted FROM projects p JOIN uses u ON u.project=p.id "
                           "WHERE u.data=? ORDER BY p.name COLLATE NOCASE, p.id");
    found.with(data);
    std::vector<StoredProject> all;
    while (found.next())
        all.push_back({found.text(0), found.text(1), found.json(2), found.text(3)});
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

std::optional<Summary> Store::summary(const std::string &data) const
{
    Statement found(*this, "SELECT count(*), min(day), max(day) FROM records WHERE data=?");
    if (!found.with(data).next())
        return std::nullopt;
    Summary summary{found.number(0)};
    if (summary.records)
        summary.days = DayRange{Day(int(found.number(1))), Day(int(found.number(2)))};
    return summary;
}

bool Store::erase(const std::string &data)
{
    return change([&] {
        if (hasPieces()
            && !(Statement(*this, "DELETE FROM pieces WHERE data=?").with(data).run()
                 && Statement(*this, "DELETE FROM pieces_until WHERE data=?").with(data).run()))
            return false;
        for (const char *sql : {"DELETE FROM uses WHERE data=?", "DELETE FROM earlier WHERE data=?",
                                "DELETE FROM records WHERE data=?", "DELETE FROM data WHERE id=?"}) {
            if (!Statement(*this, sql).with(data).run())
                return false;
        }
        if (sqlite3_changes(m_db) == 0)
            return fail("no such data");
        // The name of a file can say a lot too.
        return run("DELETE FROM imports WHERE id NOT IN (SELECT import FROM records WHERE import IS NOT NULL) "
                   "AND id NOT IN (SELECT import FROM earlier WHERE import IS NOT NULL)");
    });
}

std::int64_t Store::addImport(const std::string &source, const std::string &time, const Json &more)
{
    std::int64_t id = 0;
    const bool added = change([&] {
        if (!Statement(*this, "INSERT INTO imports(source, time, more) VALUES(?,?,?)")
                 .with(source).with(time).with(more.write()).run())
            return false;
        id = sqlite3_last_insert_rowid(m_db);
        return true;
    });
    return added ? id : 0;
}

bool Store::put(const std::string &data, const StoredRecord &record)
{
    return Statement(*this, "INSERT INTO records(" RECORD_COLUMNS ", data) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)")
        .with(record).with(data).run();
}

bool Store::add(const std::string &data, const std::vector<StoredRecord> &records)
{
    return change([&] {
        for (StoredRecord record : records) {
            record.id = 0; // the store gives it one
            if (!put(data, record))
                return false;
        }
        return true;
    });
}

std::optional<std::vector<StoredRecord>> Store::records(const std::string &data) const
{
    Statement found(*this, "SELECT " RECORD_COLUMNS " FROM records WHERE data=? ORDER BY day, time, id");
    found.with(data);
    std::vector<StoredRecord> all;
    while (found.next())
        all.push_back(found.record(0));
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

std::optional<StoredRecord> Store::record(std::int64_t id) const
{
    Statement found(*this, "SELECT " RECORD_COLUMNS " FROM records WHERE id=?");
    if (!found.with(id).next())
        return std::nullopt;
    StoredRecord record = found.record(0);
    return found.good() ? std::optional(std::move(record)) : std::nullopt;
}

bool Store::keepEarlier(std::int64_t record, Change how)
{
    if (!Statement(*this, "INSERT INTO earlier(how, data, " RECORD_COLUMNS ") "
                          "SELECT ?, data, " RECORD_COLUMNS " FROM records WHERE id=?")
             .with(std::int64_t(how)).with(record).run())
        return false;
    return sqlite3_changes(m_db) == 1 || fail("no such record");
}

bool Store::correct(const StoredRecord &record, Change how)
{
    return change([&] {
        // An update leaves columns of a newer app alone.
        return keepEarlier(record.id, how)
            && Statement(*this, "UPDATE records SET (" RECORD_COLUMNS ")=(?,?,?,?,?,?,?,?,?,?,?,?) WHERE id=?")
                   .with(record).with(record.id).run();
    });
}

bool Store::remove(std::int64_t record, Change how)
{
    return change([&] {
        return keepEarlier(record, how) && Statement(*this, "DELETE FROM records WHERE id=?").with(record).run();
    });
}

bool Store::mark(std::int64_t record, const Json &more)
{
    return change([&] {
        return Statement(*this, "UPDATE records SET more=? WHERE id=?").with(more.write()).with(record).run()
            && (sqlite3_changes(m_db) == 1 || fail("no such record"));
    });
}

bool Store::decline(const std::string &data, const StoredRecord &record)
{
    return change([&] {
        StoredRecord never = record;
        never.id = 0;
        // It has no id, because it never was a record.
        return Statement(*this, "INSERT INTO earlier(" RECORD_COLUMNS ", how, data) "
                                "SELECT ifnull(?,0), ?,?,?,?,?,?,?,?,?,?,?, ?, ?")
            .with(never).with(std::int64_t(Change::Declined)).with(data).run();
    });
}

std::optional<std::vector<EarlierRecord>> Store::earlier(const std::string &data) const
{
    Statement found(*this, "SELECT change, how, " RECORD_COLUMNS " FROM earlier WHERE data=? ORDER BY change");
    found.with(data);
    std::vector<EarlierRecord> all;
    while (found.next())
        all.push_back({found.number(0), found.record(2), Change(found.number(1))});
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

bool Store::restore(std::int64_t earlier)
{
    return change([&] {
        StoredRecord record;
        std::string data;
        bool isThere = false;
        {
            Statement found(*this, "SELECT data, EXISTS(SELECT 1 FROM records r WHERE r.id=e.id), " RECORD_COLUMNS
                                   " FROM earlier e WHERE change=?");
            if (!found.with(earlier).next())
                return found.good() ? fail("no such change") : false;
            data = found.text(0);
            isThere = found.number(1) != 0;
            record = found.record(2);
            if (!found.good())
                return false;
        }
        return isThere ? correct(record) : put(data, record);
    });
}

bool Store::bringBack(std::int64_t record)
{
    std::int64_t last = 0;
    {
        Statement found(*this, "SELECT change FROM earlier WHERE id=? AND id<>0 "
                               "AND NOT EXISTS(SELECT 1 FROM records r WHERE r.id=earlier.id) ORDER BY change DESC LIMIT 1");
        if (found.with(record).next())
            last = found.number(0);
    }
    return last ? restore(last) : change([&] { return fail("no such record to bring back"); });
}

bool Store::takeBack(std::int64_t earlier)
{
    return change([&] {
        return Statement(*this, "UPDATE earlier SET how=? WHERE change=?").with(std::int64_t(Change::Undone)).with(earlier).run()
            && (sqlite3_changes(m_db) == 1 || fail("no such change"));
    });
}

bool Store::raiseFormat(int format)
{
    Statement now(*this, "PRAGMA user_version");
    if (!now.next())
        return false;
    return now.number(0) >= format || run(("PRAGMA user_version=" + std::to_string(format)).c_str());
}

bool Store::holdsMemories()
{
    return change([&] { return raiseFormat(WithMemories); });
}

bool Store::hasPieces() const
{
    return Statement(*this, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='pieces'").next();
}

bool Store::keepPieces(const std::string &data, const std::vector<Piece> &now, Day until)
{
    return change([&] {
        // Only now, so that an older app can open My data until it has something it can't handle.
        if (!hasPieces()
            && !(run(PieceTables) && raiseFormat(WithPieces)))
            return false;
        const auto before = pieces(data);
        if (!before)
            return false;
        const PieceChanges changes = comparePieces(*before, now);
        for (const std::int64_t id : changes.gone) {
            if (!Statement(*this, "UPDATE pieces SET gone=? WHERE id=?").with(std::int64_t(until.number())).with(id).run())
                return false;
        }
        for (const Piece &piece : changes.added) {
            if (!Statement(*this, "INSERT INTO pieces(data, start, length, zone, value) VALUES(?,?,?,?,?)")
                     .with(data).with(piece.start).with(piece.end - piece.start).with(std::int64_t(piece.zone))
                     .with(piece.value).run())
                return false;
        }
        return Statement(*this, "INSERT INTO pieces_until(data, day) VALUES(?,?) "
                                "ON CONFLICT(data) DO UPDATE SET day=max(day, excluded.day)")
            .with(data).with(std::int64_t(until.number())).run();
    });
}

std::optional<std::vector<Piece>> Store::pieces(const std::string &data) const
{
    std::vector<Piece> all;
    if (!hasPieces())
        return all;
    Statement found(*this, "SELECT id, start, length, zone, value FROM pieces WHERE data=? AND gone IS NULL "
                           "ORDER BY start, id");
    found.with(data);
    while (found.next()) {
        const std::int64_t start = found.number(1);
        all.push_back({start, start + found.number(2), int(found.number(3)), found.text(4), found.number(0)});
    }
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

std::optional<Day> Store::piecesUntil(const std::string &data) const
{
    if (!hasPieces())
        return std::nullopt;
    Statement found(*this, "SELECT day FROM pieces_until WHERE data=?");
    return found.with(data).next() ? std::optional(Day(int(found.number(0)))) : std::nullopt;
}

bool Store::save(const StoredProject &project)
{
    return change([&] {
        if (project.id.empty())
            return fail("a project without an id");
        return Statement(*this, "INSERT INTO projects(id, name, settings) VALUES(?,?,?) "
                                "ON CONFLICT(id) DO UPDATE SET name=excluded.name, settings=excluded.settings")
            .with(project.id).with(project.name).with(project.settings.write()).run();
    });
}

std::optional<std::vector<StoredProject>> Store::projects(bool deleted) const
{
    Statement found(*this, "SELECT id, name, settings, deleted FROM projects WHERE (deleted<>'')=? ORDER BY name COLLATE NOCASE, id");
    found.with(std::int64_t(deleted));
    std::vector<StoredProject> all;
    while (found.next())
        all.push_back({found.text(0), found.text(1), found.json(2), found.text(3)});
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

bool Store::removeProject(const std::string &project, const std::string &time)
{
    return change([&] {
        return Statement(*this, "UPDATE projects SET deleted=? WHERE id=?").with(time).with(project).run()
            && (sqlite3_changes(m_db) == 1 || fail("no such project"));
    });
}

bool Store::restoreProject(const std::string &project)
{
    return change([&] {
        return Statement(*this, "UPDATE projects SET deleted='' WHERE id=?").with(project).run()
            && (sqlite3_changes(m_db) == 1 || fail("no such project"));
    });
}

bool Store::eraseProject(const std::string &project)
{
    return change([&] {
        return Statement(*this, "DELETE FROM uses WHERE project=?").with(project).run()
            && Statement(*this, "DELETE FROM projects WHERE id=?").with(project).run()
            && (sqlite3_changes(m_db) == 1 || fail("no such project"));
    });
}

bool Store::setUses(const std::string &project, const std::vector<Use> &uses)
{
    return change([&] {
        std::set<std::string> wanted;
        std::int64_t place = 0;
        for (const Use &use : uses) {
            wanted.insert(use.data);
            Statement kept(*this, "SELECT 1 FROM data WHERE id=? AND only_in<>'' AND only_in<>?");
            if (kept.with(use.data).with(project).next())
                return fail("this data is kept in another project");
            if (!kept.good()
                || !Statement(*this, "INSERT INTO uses(project, data, place, settings) VALUES(?,?,?,?) "
                                     "ON CONFLICT(project, data) DO UPDATE SET place=excluded.place, "
                                     "settings=excluded.settings")
                        .with(project).with(use.data).with(place++).with(use.settings.write()).run())
                return false;
        }
        const auto before = this->uses(project);
        if (!before)
            return false;
        for (const Use &use : *before) {
            if (!wanted.count(use.data)
                && !Statement(*this, "DELETE FROM uses WHERE project=? AND data=?").with(project).with(use.data).run())
                return false;
        }
        return true;
    });
}

std::optional<std::vector<Use>> Store::uses(const std::string &project) const
{
    Statement found(*this, "SELECT data, settings FROM uses WHERE project=? ORDER BY place, data");
    found.with(project);
    std::vector<Use> all;
    while (found.next())
        all.push_back({found.text(0), found.json(1)});
    return found.good() ? std::optional(std::move(all)) : std::nullopt;
}

bool Store::copyTo(const std::filesystem::path &file)
{
    std::filesystem::path unfinished = file;
    unfinished += ".unfinished";
    std::error_code ignored;
    std::filesystem::remove(unfinished, ignored);
    // Made empty first, so that nobody else can read it while it is being filled.
    std::ofstream{unfinished};
    std::filesystem::permissions(unfinished, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ignored);
    sqlite3 *copy = nullptr;
    int result = sqlite3_open(unfinished.u8string().c_str(), &copy);
    if (result == SQLITE_OK) {
        if (sqlite3_backup *backup = sqlite3_backup_init(copy, "main", m_db, "main")) {
            sqlite3_backup_step(backup, -1);
            result = sqlite3_backup_finish(backup);
        } else {
            result = sqlite3_errcode(copy);
        }
    }
    sqlite3_close(copy);
    Problem problem = Problem::None;
    // Opening it checks that it is whole.
    const bool good = result == SQLITE_OK && Store::open(unfinished, problem);
    std::error_code error;
    if (good)
        std::filesystem::rename(unfinished, file, error);
    if (good && !error)
        return true;
    std::filesystem::remove(unfinished, ignored);
    return fail(error ? error.message() : sqlite3_errstr(result == SQLITE_OK ? SQLITE_CORRUPT : result));
}

std::optional<std::vector<std::filesystem::path>> Store::eraseEverywhere(
    const std::string &data, const std::vector<std::filesystem::path> &copies)
{
    if (!erase(data))
        return std::nullopt;
    std::vector<std::filesystem::path> failed;
    for (const std::filesystem::path &file : copies) {
        std::error_code error;
        if (!std::filesystem::exists(file, error) && !error)
            continue;
        Problem problem = Problem::None;
        const auto copy = Store::open(file, problem);
        const auto held = copy ? copy->dataWhere("id=?", data) : std::nullopt;
        // A copy from before the data was there has nothing to erase.
        if (!held || (!held->empty() && !copy->erase(data)))
            failed.push_back(file);
    }
    return failed;
}

}
