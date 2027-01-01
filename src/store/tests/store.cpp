// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "check.h"
#include "store.h"

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <fstream>
#include <iterator>
#include <thread>

#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace basset;
namespace fs = std::filesystem;

static fs::path folder;
static std::string self; // the path of this program

// Runs this program again to do `job` with a file, and what it prints goes to `output`. A copy
// made with fork() alone may not use the libraries of a Mac, and crashed there at times.
static pid_t started(const char *job, const fs::path &file, int output = -1)
{
    const pid_t child = fork();
    if (child == 0) {
        if (output >= 0)
            dup2(output, STDOUT_FILENO);
        execl(self.c_str(), self.c_str(), job, file.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    return child;
}

static std::unique_ptr<Store> opened(const fs::path &file)
{
    Store::Problem problem;
    auto store = Store::open(file, problem);
    CHECK(problem == Store::Problem::None);
    CHECK(store);
    if (!store)
        std::exit(report());
    return store;
}

static Store::Problem problemOf(const fs::path &file)
{
    Store::Problem problem;
    CHECK(!Store::open(file, problem));
    return problem;
}

static std::string bytesOf(const fs::path &file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

static void sql(const fs::path &file, const char *text)
{
    sqlite3 *db = nullptr;
    sqlite3_open(file.c_str(), &db);
    SAME(sqlite3_exec(db, text, nullptr, nullptr, nullptr), SQLITE_OK);
    sqlite3_close(db);
}

static StoredRecord record(int day, const std::string &value)
{
    StoredRecord record;
    record.when = {Day(day), 8 * 3600 * 1000};
    record.value = value;
    return record;
}

static std::vector<StoredRecord> many(int count, const std::string &value)
{
    std::vector<StoredRecord> records;
    for (int i = 0; i < count; ++i)
        records.push_back(record(20000 + i, value));
    return records;
}

static long long numberIn(const fs::path &file, const char *text)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *found = nullptr;
    sqlite3_open(file.c_str(), &db);
    sqlite3_prepare_v2(db, text, -1, &found, nullptr);
    const long long number = sqlite3_step(found) == SQLITE_ROW ? sqlite3_column_int64(found, 0) : -1;
    sqlite3_finalize(found);
    sqlite3_close(db);
    return number;
}

static void keepsEverything()
{
    const fs::path file = folder / "all.db";
    {
        auto store = opened(file);
        Json facts = Json::object();
        facts.set("unit", "hours");
        CHECK(store->save(StoredData{"sleep", "Sleep", "Made-up watch", {}, facts}));
        const auto import = store->addImport("Made-up watch", "2026-12-31T08:00:00Z");
        CHECK(import > 0);
        StoredRecord span{0, {Day(20001), 1000}, When{Day(20002), 5}, -330, "a \"quoted\"\nnöte", "open", "ID-1", import, 7, {}};
        span.more = Json::object();
        span.more.set("later", 1.5);
        CHECK(store->add("sleep", {span, StoredRecord{0, {Day(20000)}, {}, {}, "7,5", {}, {}, 0, {}, Json::object()}}));
        CHECK(!store->add("sleep", {span})); // the source's ID is there already
        CHECK(!store->add("nothing", {record(1, "x")})); // no such data
    }
    const auto store = opened(file);
    const auto all = store->records("sleep");
    CHECK(all && all->size() == 2);
    SAME(all->at(0).value, "7,5");
    CHECK(all->at(0).when.isWholeDay() && !all->at(0).until && !all->at(0).zone && !all->at(0).row);
    const StoredRecord &span = all->at(1);
    CHECK(span.when == (When{Day(20001), 1000}) && span.until == (When{Day(20002), 5}));
    SAME(span.zone.value_or(0), -330);
    SAME(span.value, "a \"quoted\"\nnöte");
    SAME(span.status, "open");
    SAME(span.sourceId, "ID-1");
    SAME(span.row.value_or(0), 7);
    SAME(span.more["later"].toNumber(), 1.5);
    SAME(store->allData()->at(0).facts["unit"].toText(), "hours");
}

static void projectsShareData()
{
    auto store = opened(folder / "share.db");
    for (const char *id : {"mood", "steps", "defects"})
        CHECK(store->save(StoredData{id, id, {}, {}, Json::object()}));
    CHECK(store->save(StoredProject{"a", "First", Json::object()}));
    CHECK(store->save(StoredProject{"b", "Second", Json::object()}));
    Json daily = Json::object();
    daily.set("combine", "average");
    CHECK(store->setUses("a", {{"steps"}, {"mood", daily}}));
    CHECK(store->setUses("b", {{"mood"}}));

    // The same records, with settings of their own.
    CHECK(store->add("mood", {record(20000, "Pleasant")}));
    SAME(store->uses("a")->at(1).settings["combine"].toText(), "average");
    CHECK(store->uses("b")->at(0).settings["combine"].type() == Json::Null);
    SAME(store->usedBy("mood")->size(), 2u);

    // Taking it out of one project changes nothing else.
    CHECK(store->setUses("a", {{"steps"}}));
    SAME(store->uses("b")->size(), 1u);
    SAME(store->records("mood")->size(), 1u);

    // Only in one project.
    CHECK(!store->save(StoredData{"mood", "mood", {}, "a", Json::object()})); // b uses it
    CHECK(store->save(StoredData{"defects", "defects", {}, "a", Json::object()}));
    SAME(store->dataFor("a")->size(), 3u);
    SAME(store->dataFor("b")->size(), 2u);
    CHECK(!store->setUses("b", {{"steps"}, {"defects"}}));
    SAME(store->uses("b")->at(0).data, "mood"); // nothing of the failed change was made
    CHECK(store->setUses("a", {{"defects"}}));

    // Deleting a project keeps its data, and the project can come back as it was.
    CHECK(store->removeProject("a", "2026-12-31"));
    SAME(store->projects()->size(), 1u);
    SAME(store->projects(true)->at(0).deleted, "2026-12-31");
    SAME(store->allData()->size(), 3u);
    SAME(store->dataFor("b")->size(), 2u); // and still doesn't show it to others
    CHECK(store->restoreProject("a"));
    SAME(store->uses("a")->at(0).data, "defects");
    CHECK(store->eraseProject("a"));
    SAME(store->allData()->size(), 3u);
    CHECK(!store->eraseProject("a"));
}

static void onlyTheOwnerCanRead()
{
    const fs::path file = folder / "private.db";
    const fs::path copy = folder / "private-copy.db";
    const auto store = opened(file);
    CHECK(store->copyTo(copy));
    for (const fs::path &one : {file, copy})
        CHECK(fs::status(one).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
}

static void correctionsKeepWhatWasThere()
{
    auto store = opened(folder / "earlier.db");
    CHECK(store->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
    CHECK(store->add("mood", {record(20000, "Neutral")}));
    StoredRecord changed = store->records("mood")->at(0);
    changed.value = "Pleasant";
    CHECK(store->correct(changed));
    SAME(store->records("mood")->at(0).value, "Pleasant");
    CHECK(store->remove(changed.id));
    CHECK(store->records("mood")->empty());
    const auto earlier = *store->earlier("mood");
    SAME(earlier.size(), 2u);
    CHECK(earlier[0].how == Change::Corrected && earlier[1].how == Change::Deleted);
    CHECK(store->restore(earlier[1].id));
    SAME(store->records("mood")->at(0).value, "Pleasant");
    CHECK(store->restore(earlier[0].id));
    SAME(store->records("mood")->at(0).value, "Neutral");
    SAME(store->records("mood")->at(0).id, changed.id);
    SAME(store->earlier("mood")->size(), 3u); // Pleasant is kept too

    // What the user takes back at once comes back as the same record.
    CHECK(store->remove(changed.id));
    CHECK(store->bringBack(changed.id));
    CHECK(!store->bringBack(changed.id)); // it is there already
    SAME(store->record(changed.id)->value, "Neutral");
    CHECK(store->takeBack(store->earlier("mood")->back().id));
    CHECK(store->earlier("mood")->back().how == Change::Undone);

    // What the user didn't want from the source, and a mark, change no record.
    CHECK(store->decline("mood", record(20001, "Unpleasant")));
    CHECK(store->earlier("mood")->back().how == Change::Declined);
    SAME(store->earlier("mood")->back().was.value, "Unpleasant");
    SAME(store->earlier("mood")->size(), 5u);
    Json more = Json::object();
    more.set("here", true);
    CHECK(store->mark(changed.id, more));
    CHECK(store->record(changed.id)->more["here"].toBool());
    SAME(store->earlier("mood")->size(), 5u);
    const Summary summary = *store->summary("mood");
    CHECK(summary.records == 1 && summary.days->first.number() == 20000);
    CHECK(!store->summary("nothing")->days);
    CHECK(!store->mark(999, more));
    CHECK(!store->bringBack(0));
    CHECK(!store->remove(999));
    CHECK(!store->restore(999));
}

static void erasingIsForGood()
{
    const fs::path file = folder / "erase.db";
    const fs::path copy = folder / "erase-copy.db";
    const fs::path older = folder / "erase-older.db";
    auto store = opened(file);
    CHECK(store->copyTo(older)); // from before the data was there
    CHECK(store->save(StoredData{"secret", "SECRET-NAME", "SECRET-SOURCE", {}, Json::object()}));
    CHECK(store->save(StoredData{"other", "Other", {}, {}, Json::object()}));
    CHECK(store->save(StoredProject{"a", "First", Json::object()}));
    CHECK(store->setUses("a", {{"secret"}, {"other"}}));
    auto records = many(500, "SECRET-VALUE");
    const auto import = store->addImport("SECRET-FILE", "now");
    for (auto &one : records)
        one.import = import;
    CHECK(store->add("secret", records));
    CHECK(store->add("other", many(5, "KEPT")));
    CHECK(store->remove(store->records("secret")->at(0).id));
    CHECK(store->copyTo(copy));
    CHECK(bytesOf(copy).find("SECRET") != std::string::npos);

    const fs::path broken = folder / "erase-broken.db";
    std::ofstream(broken) << std::string(5000, 'x');
    const auto failed = store->eraseEverywhere("secret", {copy, older, broken, folder / "not-there.db"});
    CHECK(failed && failed->size() == 1 && failed->front() == broken);
    CHECK(!fs::exists(folder / "not-there.db"));
    for (const fs::path &one : {file, copy, older})
        CHECK(bytesOf(one).find("SECRET") == std::string::npos);
    SAME(store->records("other")->size(), 5u);
    SAME(store->uses("a")->size(), 1u);
    CHECK(!store->erase("secret"));
}

static void keepsPieces()
{
    const fs::path file = folder / "pieces.db";
    const fs::path copy = folder / "pieces-copy.db";
    auto store = opened(file);
    CHECK(store->save(StoredData{"sleep", "Sleep", {}, {}, Json::object()}));
    CHECK(store->save(StoredData{"other", "Other", {}, {}, Json::object()}));
    // An older app can open it until there is something it can't handle.
    SAME(numberIn(file, "PRAGMA user_version"), 1);
    CHECK(store->pieces("sleep")->empty());
    CHECK(!store->piecesUntil("sleep"));
    CHECK(!store->keepPieces("not there", {{0, 1, 0, "deep"}}, Day(2)));
    SAME(numberIn(file, "PRAGMA user_version"), 1); // all or nothing

    const std::vector<Piece> night{{5000, 9000, 60, "SECRET-STAGE"}, {1000, 5000, 60, "core"}};
    CHECK(store->keepPieces("sleep", night, Day(2)));
    SAME(numberIn(file, "PRAGMA user_version"), 2);
    const auto pieces = store->pieces("sleep");
    SAME(pieces->size(), 2u);
    SAME(pieces->at(0).value, "core");
    SAME(pieces->at(1).end, 9000);
    SAME(pieces->at(1).zone, 60);
    SAME(store->piecesUntil("sleep")->number(), 2);
    // What gave way is still in the file.
    CHECK(store->keepPieces("sleep", {{1000, 5000, 0, "core"}}, Day(3)));
    SAME(store->pieces("sleep")->size(), 1u);
    SAME(numberIn(file, "SELECT count(*) FROM pieces"), 2);
    CHECK(store->keepPieces("sleep", {}, Day(1)));
    SAME(store->pieces("sleep")->size(), 1u);
    SAME(store->piecesUntil("sleep")->number(), 3);

    CHECK(store->copyTo(copy));
    SAME(opened(copy)->pieces("sleep")->size(), 1u);
    store = nullptr;
    store = opened(file);
    SAME(store->pieces("sleep")->size(), 1u);
    CHECK(store->eraseEverywhere("sleep", {copy})->empty());
    for (const fs::path &one : {file, copy}) {
        CHECK(bytesOf(one).find("SECRET") == std::string::npos);
        SAME(numberIn(one, "SELECT count(*) FROM pieces"), 0);
    }
}

// An app that can't tell what is from memory must not open it. Only from then on.
static void saysThatItHoldsMemories()
{
    const fs::path file = folder / "memories.db";
    auto store = opened(file);
    CHECK(store->save(StoredData{"sleep", "Sleep", {}, {}, Json::object()}));
    SAME(numberIn(file, "PRAGMA user_version"), 1);
    CHECK(!store->change([&] { return store->holdsMemories() && false; }));
    SAME(numberIn(file, "PRAGMA user_version"), 1); // all or nothing
    CHECK(store->holdsMemories());
    SAME(numberIn(file, "PRAGMA user_version"), 3);
    CHECK(store->keepPieces("sleep", {{0, 1, 0, "deep"}}, Day(2)));
    SAME(numberIn(file, "PRAGMA user_version"), 3); // pieces don't lower it
    store = nullptr;
    SAME(opened(file)->pieces("sleep")->size(), 1u);
}

static void leavesFilesWithProblemsAlone()
{
    const fs::path good = folder / "good.db";
    {
        auto store = opened(good);
        CHECK(store->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
        CHECK(store->add("mood", many(3000, "Neutral")));
    }
    const auto unchanged = [](const fs::path &file, Store::Problem expected) {
        const std::string before = bytesOf(file);
        CHECK(problemOf(file) == expected);
        CHECK(bytesOf(file) == before);
    };
    const fs::path newer = folder / "newer.db";
    fs::copy_file(good, newer);
    sql(newer, "PRAGMA user_version=4");
    unchanged(newer, Store::Problem::Newer);

    const fs::path another = folder / "another.db";
    sql(another, "CREATE TABLE something(x)");
    unchanged(another, Store::Problem::NotOurs);

    const fs::path text = folder / "text.db";
    std::ofstream(text) << std::string(5000, 'x');
    unchanged(text, Store::Problem::Damaged);

    const fs::path cut = folder / "cut.db";
    fs::copy_file(good, cut);
    fs::resize_file(cut, fs::file_size(cut) / 2);
    unchanged(cut, Store::Problem::Damaged);

    const fs::path scratched = folder / "scratched.db";
    fs::copy_file(good, scratched);
    {
        std::fstream file(scratched, std::ios::in | std::ios::out | std::ios::binary);
        file.seekp(std::streamoff(fs::file_size(good) / 2 / 4096 * 4096));
        file << std::string(4096, '\x7f');
    }
    unchanged(scratched, Store::Problem::Damaged);

    CHECK(problemOf(folder / "no-such-folder" / "x.db") == Store::Problem::CantOpen);
    // A copy that can't be made leaves the good one.
    CHECK(!opened(good)->copyTo(folder / "no-such-folder" / "x.db"));
}

// A newer app may add a column without raising the format.
static void keepsWhatANewerAppAdded()
{
    const fs::path file = folder / "added.db";
    {
        auto store = opened(file);
        CHECK(store->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
        CHECK(store->add("mood", {record(20000, "Neutral")}));
    }
    sql(file, "ALTER TABLE records ADD COLUMN place TEXT; UPDATE records SET place='made-up town';"
              "ALTER TABLE data ADD COLUMN color TEXT; UPDATE data SET color='green'");
    {
        auto store = opened(file);
        StoredRecord changed = store->records("mood")->at(0);
        changed.value = "Pleasant";
        CHECK(store->correct(changed));
        CHECK(store->save(StoredData{"mood", "My mood", {}, {}, Json::object()}));
    }
    sqlite3 *db = nullptr;
    sqlite3_open(file.c_str(), &db);
    int rows = 0;
    sqlite3_exec(db, "SELECT 1 FROM records, data WHERE place='made-up town' AND color='green' AND value='Pleasant'",
                 [](void *count, int, char **, char **) { return ++*static_cast<int *>(count), 0; }, &rows, nullptr);
    sqlite3_close(db);
    SAME(rows, 1);
}

constexpr int Batch = 200;

static int saveUntilStopped(const fs::path &file)
{
    Store::Problem problem;
    const auto store = Store::open(file, problem);
    // First it says that it is there, and then each time that it saved.
    while (store && write(STDOUT_FILENO, "x", 1) == 1 && store->add("mood", many(Batch, "Neutral"))) { }
    return 1;
}

// The app is killed while it saves, again and again, at another moment each time.
static void survivesBeingStopped()
{
    const fs::path file = folder / "stopped.db";
    CHECK(opened(file)->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
    std::size_t before = 0;
    int stoppedHalfway = 0;
    for (int round = 0; round < 40; ++round) {
        int saved[2];
        if (pipe(saved) != 0)
            std::exit(1);
        const pid_t child = started("save", file, saved[1]);
        close(saved[1]);
        char one;
        const bool isThere = read(saved[0], &one, 1) == 1;
        CHECK(isThere);
        std::this_thread::sleep_for(std::chrono::microseconds(3000 + round * 700));
        kill(child, SIGKILL);
        waitpid(child, nullptr, 0);
        std::size_t said = 0;
        while (read(saved[0], &one, 1) == 1)
            ++said;
        close(saved[0]);
        stoppedHalfway += fs::exists(file.string() + "-journal");
        const auto records = opened(file)->records("mood");
        CHECK(records);
        const std::size_t now = records->size() / Batch;
        SAME(records->size() % Batch, 0u); // never a part of a change
        CHECK(now >= before + said); // everything it said was saved is there
        CHECK(now <= before + said + 1);
        before = now;
    }
    CHECK(before > 0);
    std::cout << "stopped in the middle of a save " << stoppedHalfway << " times of 40\n";
    CHECK(stoppedHalfway > 0);
}

// No more than this can be written, as on a full disk.
static int saveToAFullDisk(const fs::path &file)
{
    auto store = opened(file);
    std::signal(SIGXFSZ, SIG_IGN);
    const rlim_t limit = rlim_t(fs::file_size(file) + 8192);
    const rlimit full{limit, limit};
    setrlimit(RLIMIT_FSIZE, &full);
    CHECK(!store->add("mood", many(20000, "Neutral")));
    CHECK(!store->lastError().empty());
    SAME(store->records("mood")->size(), 100u);
    const fs::path copy = file.parent_path() / "full-copy.db";
    CHECK(!store->copyTo(copy) || opened(copy));
    CHECK(store->remove(store->records("mood")->at(0).id)); // it still works
    return failures ? 1 : 0;
}

static void survivesAFullDisk()
{
    const fs::path file = folder / "full.db";
    {
        auto store = opened(file);
        CHECK(store->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
        CHECK(store->add("mood", many(100, "Neutral")));
    }
    const pid_t child = started("full", file);
    int status = 1;
    waitpid(child, &status, 0);
    SAME(status, 0);
    SAME(opened(file)->records("mood")->size(), 99u);
}

static void changesAllOrNothing()
{
    auto store = opened(folder / "one.db");
    CHECK(store->save(StoredData{"mood", "Mood", {}, {}, Json::object()}));
    CHECK(!store->change([&] {
        CHECK(store->add("mood", many(10, "Neutral")));
        store->add("nothing", many(1, "Neutral")); // fails, and nobody looks at the answer
        return true;
    }));
    CHECK(store->records("mood")->empty());
    CHECK(store->add("mood", many(1, "Neutral")));
}

int main(int count, char **arguments)
{
    self = arguments[0];
    if (count == 3)
        return std::string(arguments[1]) == "save" ? saveUntilStopped(arguments[2]) : saveToAFullDisk(arguments[2]);
    folder = fs::temp_directory_path() / ("basset-store-" + std::to_string(getpid()));
    fs::create_directories(folder);
    keepsEverything();
    projectsShareData();
    onlyTheOwnerCanRead();
    correctionsKeepWhatWasThere();
    erasingIsForGood();
    keepsPieces();
    saysThatItHoldsMemories();
    leavesFilesWithProblemsAlone();
    keepsWhatANewerAppAdded();
    changesAllOrNothing();
    survivesBeingStopped();
    survivesAFullDisk();
    fs::remove_all(folder);
    return report();
}
