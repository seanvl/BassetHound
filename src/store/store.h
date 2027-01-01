// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dates.h"
#include "json.h"
#include "pieces.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

// My data: everything the user has, in one SQLite database. Data is kept once, and any
// number of projects can use it, each with settings of its own.
//
// Every change is made completely or not at all, also when the app is stopped halfway.
// Reading gives nothing when something is wrong, never a part that looks like all of it.
namespace basset {

// Something that was recorded, such as mood. What the app knows about it, such as its
// unit, is in `facts` and counts in every project.
struct StoredData
{
    std::string id;
    std::string name;
    std::string source; // where it came from, such as Apple Health
    std::string onlyIn; // the one project that may use it, or empty if all may
    Json facts = Json::object();
};

// One record, as its source gave it.
struct StoredRecord
{
    std::int64_t id = 0; // given by the store
    When when;
    std::optional<When> until = {}; // for a span; a span that is still going on has the status "open"
    std::optional<int> zone = {}; // minutes ahead of UTC, if known
    std::string value; // as it was written
    std::string status = {}; // such as "skipped", apart from the value
    std::string sourceId = {}; // what the source calls it, if it does
    std::int64_t import = 0; // which import brought it, or 0 if it was logged by hand
    std::optional<int> row = {}; // its row there, which links values that belong together
    Json more = Json::object(); // for fields that are added later
};

// Why something is no longer, or never was, among the records.
enum class Change {
    Corrected,
    Deleted,
    Undone, // the user took back what they had just done, as if it never happened
    Declined, // the source has it, and the user chose to keep something else
};

// How a record was before it was changed.
struct EarlierRecord
{
    std::int64_t id = 0;
    StoredRecord was;
    Change how = Change::Corrected;
};

// How much there is of something.
struct Summary
{
    std::int64_t records = 0;
    std::optional<DayRange> days = {}; // nothing without records
};

struct StoredProject
{
    std::string id;
    std::string name;
    Json settings = Json::object();
    std::string deleted = {}; // when, for one that can still come back
};

// One of the data sets that a project uses, and how it shows it.
struct Use
{
    std::string data;
    Json settings = Json::object();
};

class Store
{
public:
    enum class Problem {
        None,
        CantOpen, // no permission, no space, or no such folder
        Damaged,
        NotOurs, // a database of another app
        Newer, // a newer version of the app made it
    };

    // Opens the database, or makes it if there is no such file. A file with a problem is
    // left as it is.
    static std::unique_ptr<Store> open(const std::filesystem::path &file, Problem &problem);
    ~Store();
    Store(const Store &) = delete;
    Store &operator=(const Store &) = delete;

    // Makes several changes as one. If one of them fails or `steps` returns false, none is made.
    bool change(const std::function<bool()> &steps);
    // What went wrong last, for the log. It never holds the user's data.
    const std::string &lastError() const { return m_error; }

    // Data. Saving keeps the records.
    bool save(const StoredData &data);
    std::optional<std::vector<StoredData>> allData() const;
    std::optional<StoredData> data(const std::string &id) const; // nothing also if it isn't there
    // What a project may choose from: everything that is not kept in another project only.
    std::optional<std::vector<StoredData>> dataFor(const std::string &project) const;
    std::optional<Summary> summary(const std::string &data) const;
    // The projects that use it, also deleted ones that can still come back.
    std::optional<std::vector<StoredProject>> usedBy(const std::string &data) const;
    // Deletes it for good, with all its records, in every project. It can't come back.
    // False also if there is no such data.
    bool erase(const std::string &data);

    // Says that some of the data is from memory. From then on, an app that can't tell leaves the
    // database alone.
    bool holdsMemories();

    // An import, to say which records came in together. Returns its id, or 0 if it fails.
    std::int64_t addImport(const std::string &source, const std::string &time, const Json &more = Json::object());

    // Records, in order of time. Adding fails if the source's ID is there already.
    bool add(const std::string &data, const std::vector<StoredRecord> &records);
    std::optional<std::vector<StoredRecord>> records(const std::string &data) const;
    std::optional<StoredRecord> record(std::int64_t id) const;
    // Both keep how the record was.
    bool correct(const StoredRecord &record, Change how = Change::Corrected);
    bool remove(std::int64_t record, Change how = Change::Deleted);
    // Changes only `more`, which says things about the record. That keeps no earlier one.
    bool mark(std::int64_t record, const Json &more);
    // Keeps something that never became a record.
    bool decline(const std::string &data, const StoredRecord &record);
    // Oldest change first.
    std::optional<std::vector<EarlierRecord>> earlier(const std::string &data) const;
    // Puts a record back as it was then. What it was until now is kept too.
    bool restore(std::int64_t earlier);
    // Puts a removed record back the way it was last.
    bool bringBack(std::int64_t record);
    // Says that the user took a change back. It stays in the list as that.
    bool takeBack(std::int64_t earlier);

    // The smaller pieces behind the records, see pieces.h. `now` is all that the source has, up
    // to the start of the day `until`. Pieces that gave way are kept, but no longer read.
    bool keepPieces(const std::string &data, const std::vector<Piece> &now, Day until);
    // In order of time.
    std::optional<std::vector<Piece>> pieces(const std::string &data) const;
    // Until when the source was read. Nothing also if it never was.
    std::optional<Day> piecesUntil(const std::string &data) const;

    // Projects. Deleting one keeps its data, and also the settings, so that it can come back.
    // `time` is when that was.
    bool save(const StoredProject &project);
    std::optional<std::vector<StoredProject>> projects(bool deleted = false) const;
    bool removeProject(const std::string &project, const std::string &time);
    bool restoreProject(const std::string &project);
    // Forgets the project and its settings. Its data stays.
    bool eraseProject(const std::string &project);

    // Which data a project uses, in its order. This replaces the whole list, and fails if
    // one of them is kept in another project only.
    bool setUses(const std::string &project, const std::vector<Use> &uses);
    std::optional<std::vector<Use>> uses(const std::string &project) const;

    // Writes a complete copy, and checks that it can be read. A file that is there is
    // replaced only once the copy is good.
    bool copyTo(const std::filesystem::path &file);
    // The same as erase(), and then also in each of these copies. Returns the copies
    // where it failed, or nothing if the data itself could not be erased.
    std::optional<std::vector<std::filesystem::path>> eraseEverywhere(
        const std::string &data, const std::vector<std::filesystem::path> &copies);

private:
    explicit Store(sqlite3 *db) : m_db(db) {}
    class Statement;
    bool run(const char *sql) const;
    bool fail(const std::string &what) const;
    bool keepEarlier(std::int64_t record, Change how);
    bool hasPieces() const;
    bool raiseFormat(int format); // never lowers it
    bool put(const std::string &data, const StoredRecord &record);
    std::optional<std::vector<StoredData>> dataWhere(const char *condition, const std::string &value) const;

    sqlite3 *m_db;
    int m_depth = 0;
    bool m_failed = false;
    mutable std::string m_error;
};

}
