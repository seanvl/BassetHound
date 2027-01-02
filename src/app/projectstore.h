// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "library.h"
#include "project.h"
#include "store.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QList>
#include <QStringList>

#include <map>
#include <set>

// The projects and My data on this device. Nothing here sends them anywhere.
//
// Data is there once, and each project that uses it shows it in its own way. In memory every
// project has a complete copy of its data sets, which makes them easy to work with. This
// class saves what changed in one of them, and brings the others up to date.
class ProjectStore
{
    Q_DECLARE_TR_FUNCTIONS(ProjectStore)

public:
    // Opens My data in this folder. isOpen() says whether that worked.
    explicit ProjectStore(const QString &folder);

    bool isOpen() const { return bool(m_store); }
    // Why My data could not be opened, or else what is good to know once.
    const QString &notice() const { return m_notice; }
    // The day of the last good copy, if My data is damaged and there is one.
    QDate copyToUse() const { return m_copyToUse; }
    // Puts the damaged file aside and goes on with that copy. Returns an error, or nothing.
    QString useCopy();

    // The oldest one first.
    const QList<basset::Project> &projects() const { return m_projects; }
    const basset::Project *find(const QString &id) const; // or null

    // Saves a new or changed project with its data, all of it or nothing. A data set that is
    // no longer in it stays in My data. New records that were not logged by hand came from
    // `imported`. Returns an error to show, or nothing.
    QString save(const basset::Project &project, const QString &imported = {});
    // The same, and then `kept` takes the place of `joined` in every project, because it has
    // all its records now. `joined` is erased.
    QString saveJoined(const basset::Project &project, const std::string &kept, const std::string &joined);

    // Notes that the health app has these versions of records, by the id it knows them by.
    // Returns an error to show, or nothing.
    QString markInHealth(const std::map<std::string, int> &versions);

    // Keeps the smaller pieces behind the figures from a health app, for what the project has
    // from there. False if that failed. The figures are saved all the same, and the next look
    // at the source brings the pieces again.
    bool keepPieces(const QString &project, const std::map<std::string, std::vector<basset::Piece>> &pieces,
                    basset::Day until);

    // A deleted project can come back for 30 days. Its data stays in My data.
    QString remove(const QString &id);
    QString bringBack(const QString &id, const QString &name);
    struct Deleted
    {
        QString id;
        QString name;
        QDate when;
    };
    QList<Deleted> deletedProjects() const;

    // What there is to know about something in My data, without its records.
    struct Held
    {
        QString id;
        QString name;
        QString source;
        basset::Summary summary;
        QStringList projects; // that use it
        QStringList deletedProjects; // that use it, and can still come back
        QString onlyIn; // the id of the one project that may use it, or empty
        std::optional<basset::Memory> memory = {}; // if it is from memory, and no data set
        basset::Reading reading = {}; // the way that a project shows it at first
    };
    // Everything, or what a project may choose from and does not use yet.
    QList<Held> held() const;
    QList<Held> heldFor(const basset::Project &project) const;
    std::optional<Held> held(const std::string &data) const;
    // With its records, and the way that a project shows it at first.
    std::optional<basset::DataSet> read(const std::string &data) const;
    // The same for what is from memory, which read() gives nothing for.
    std::optional<basset::Memory> readMemory(const std::string &id) const;
    // Brings a deleted one back in every project that had it.
    QString bringBackMemory(const QString &id);

    // Lets every project use it. Returns an error to show, or nothing.
    QString shareWithAll(const QString &data);
    // Deletes it for good, also from the copies that the app made. `left` gets the files where
    // that failed.
    QString erase(const QString &data, QStringList *left);

    // How the projects are arranged. If the file can't be read, `problem` says so.
    basset::Library loadLibrary(QString *problem);
    // Returns an error to show, or nothing. A file that this app can't read is
    // copied first, and nothing is saved if that fails.
    QString saveLibrary(const basset::Library &library);

    // Works out what it shows, if it has a recipe of its own. Nothing is saved.
    void workOut(basset::Project &project) const;

    // Adds a rejected import to the log: where and why, never the values.
    void logRejected(const QString &fileName, const QStringList &reasons) const;

private:
    using Touched = std::set<std::string>; // the ids of data sets
    void open();
    void loadAll();
    // Copies My data before the first change of a day, and keeps a few of those copies.
    void copyForToday();
    QStringList copies() const; // their paths, the newest first
    QString notSaved() const;
    static QString saveProblem(const QString &error);
    bool write(const basset::Project &project, const QString &imported, Touched &touched);
    bool writeRecords(const basset::DataSet *old, const basset::DataSet &set, const QString &imported,
                      std::int64_t &import);
    bool writeMemory(const basset::Memory &memory, const basset::Project *before, Touched &touched);
    static std::vector<basset::Use> usesOf(const basset::Project &project);
    // The other projects chose how to show it when it still was something else.
    bool startAnew(const std::string &data, const basset::Reading &reading, const std::string &except);
    // Puts what is saved now in every project that uses it.
    void bringUpToDate(const Touched &touched);
    Held heldFrom(const basset::StoredData &data) const;
    QString libraryPath() const;

    QDir m_folder;
    QString m_file; // My data
    std::unique_ptr<basset::Store> m_store;
    QList<basset::Project> m_projects;
    QString m_notice;
    QDate m_copyToUse;
    QDate m_copied; // when copyForToday() last did its work
    bool m_libraryUnread = false; // there is a file, and what is in it is not loaded
};
