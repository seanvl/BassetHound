// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "entries.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// Entries made by hand: the screen for logging, and the list for correcting them.
// QML calls it App.log.
class LogModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // When the entry is for. It follows the clock until the user changes it.
    Q_PROPERTY(QString date READ date NOTIFY whenChanged)
    Q_PROPERTY(QString time READ time NOTIFY whenChanged) // empty for the whole day
    Q_PROPERTY(QString dateError READ dateError NOTIFY whenChanged)
    Q_PROPERTY(QString timeError READ timeError NOTIFY whenChanged)
    Q_PROPERTY(bool isNow READ isNow NOTIFY whenChanged)

    // One for each thing that can be logged: key, name, way, yes, no, options, unit, last,
    // error, saved and ways. `way` is yesno, levels, scale, number, words or note.
    Q_PROPERTY(QVariantList things READ things NOTIFY changed)
    // What is there already: name, when, old and new. `adds` says whether the new one can be
    // added to it, and `together` is what the day then comes to.
    Q_PROPERTY(QVariantMap conflict READ conflict NOTIFY changed)
    Q_PROPERTY(QString newNameError READ newNameError NOTIFY changed)
    Q_PROPERTY(QString newValueError READ newValueError NOTIFY changed)

    // The entries of one data set, newest first: place, when and value.
    Q_PROPERTY(QString listed READ listed NOTIFY changed) // the name of the data set
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(int moreEntries READ moreEntries NOTIFY changed) // that are not in the list yet

public:
    LogModel(std::function<const basset::Project *()> project, std::function<bool(const basset::Project &)> save,
             QObject *parent = nullptr);

    QString date() const;
    QString time() const;
    QString dateError() const { return m_dateError; }
    QString timeError() const { return m_timeError; }
    bool isNow() const { return !m_when; }
    QVariantList things() const;
    QVariantMap conflict() const;
    QString newNameError() const { return m_newNameError; }
    QString newValueError() const { return m_newValueError; }
    QString listed() const;
    QVariantList entries() const;
    int moreEntries() const;

    // Changes when the entry is for. What can't be read stays as it was typed, with the
    // reason in dateError or timeError, and nothing is saved until it is corrected.
    Q_INVOKABLE void setWhen(const QString &date, const QString &time);
    Q_INVOKABLE void useNow();

    // Saves an entry. Returns whether it was saved; if not, the thing has an error, or
    // there is a conflict for the user to settle.
    Q_INVOKABLE bool log(const QString &key, const QString &value);
    Q_INVOKABLE void settle(bool useNew);
    // Saves it next to what is there, so that the day adds up.
    Q_INVOKABLE void addToDay();
    // Takes back the entry that was just saved.
    Q_INVOKABLE void undo();
    // Starts something new with its first entry. `way` is yesno, scale, number or note.
    // Several of a number on one day are added up if `addUp` says so, or averaged.
    Q_INVOKABLE bool create(const QString &name, const QString &way, const QString &unit, const QString &value,
                            bool addUp = false);
    // Whether numbers with that name and unit most likely add up.
    Q_INVOKABLE static bool addsUp(const QString &name, const QString &unit);
    // What yes and no would be called for something with that name.
    Q_INVOKABLE static QStringList answersFor(const QString &name);
    // Changes how a thing is logged, to yesno, levels or scale.
    Q_INVOKABLE void setWay(const QString &key, const QString &way);

    // Lists the entries of a data set. Returns whether there is one.
    bool list(const QString &key);
    Q_INVOKABLE void showMore();
    // An entry in the list, for correcting: way, options, yes, no, date, time and value.
    Q_INVOKABLE QVariantMap entry(int place) const;
    // Returns what is wrong, as date, time or value. Nothing if it was saved.
    Q_INVOKABLE QVariantMap correct(int place, const QString &date, const QString &time, const QString &value);
    Q_INVOKABLE void remove(int place);

    // Forgets what is on the screen.
    void clear();
    void refresh() { emit changed(); }
    void setClock(std::function<QDateTime()> clock) { m_clock = std::move(clock); } // for tests

signals:
    void changed();
    void whenChanged();

private:
    const basset::DataSet *find(const QString &key) const;
    basset::When now() const;
    // Reads what was typed. Nothing if something is wrong, which the errors then say.
    std::optional<basset::When> readWhen(const QString &date, const QString &time, QString &dateError,
                                         QString &timeError) const;
    // The text to keep for a value, or nothing and what is wrong with it.
    static std::optional<std::string> textFor(const basset::Reading &reading, const QString &value, QString &error);
    static QString shown(const basset::Reading &reading, const std::string &text);
    QString shown(const basset::When &when) const;
    enum class Put { Next, Instead, AddUp };
    bool put(const QString &key, const basset::Record &record, Put how);

    struct Saved
    {
        QString key;
        QString text;
        basset::Record record;
        std::vector<basset::Record> before = {}; // what it replaced
        std::optional<basset::Combine> combine = {}; // how the day was combined, if that changed
        bool isNew = false; // whether the data set was made for it
        bool canUndo = false;
    };

    std::function<const basset::Project *()> m_project;
    std::function<bool(const basset::Project &)> m_save;
    std::function<QDateTime()> m_clock;
    std::optional<basset::When> m_when; // nothing while it follows the clock
    QString m_date; // as typed
    QString m_time;
    QString m_dateError;
    QString m_timeError;
    QString m_errorKey;
    QString m_error;
    std::optional<Saved> m_saved;
    std::optional<std::pair<QString, basset::Record>> m_conflict;
    QString m_newNameError;
    QString m_newValueError;
    QString m_listed; // the key of a data set
    int m_most = 0;
};
