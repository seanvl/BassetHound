// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "healthsaver.h"
#include "entries.h"
#include "library.h"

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

    // What the screen shows: empty for the list, the key of a thing, "new" for something new,
    // "span" for something new that takes a while, or "tap" for choosing what can be logged with one tap.
    Q_PROPERTY(QString showing READ showing WRITE setShowing NOTIFY showingChanged)
    // Whether the thing was opened from its list of entries, to go back there.
    Q_PROPERTY(bool fromEntries READ fromEntries NOTIFY showingChanged)

    // One for each thing that can be logged: key, name, way, yes, no, options, unit, last,
    // error, saved and ways. `way` is yesno, levels, scale, count, span, number, words or note.
    // `openSince` is when a span began that is still going.
    // `source` is where it came from, and `warns` whether to say that a new entry stays in
    // this app. `savable` is whether it could be saved in Apple Health too, and `saves` whether
    // it is. `usual` is how many of the options come first because they are used most; the others
    // follow by name. It is 0 when there are few. `leads` is the mood, which has its own place.
    // `archived` is a medication that is no longer in use. `day` is the last one in short, and
    // `at` orders them by it.
    // `oneTap` is whether it is among those, and `today` how often it was counted.
    Q_PROPERTY(QVariantList things READ things NOTIFY changed)
    // The entry that was just saved: text and canUndo.
    Q_PROPERTY(QVariantMap saved READ saved NOTIFY changed)
    // Where data came from: name, count, newest, isHealth, savable, and whether it reminds that a new
    // entry stays in this app.
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    // What is wrong with the dates of a span: first and last.
    Q_PROPERTY(QVariantMap spanErrors READ spanErrors NOTIFY changed)
    // What is there already: name, when, old and new. `adds` says whether the new one can be
    // added to it, and `together` is what the day then comes to.
    Q_PROPERTY(QVariantMap conflict READ conflict NOTIFY changed)
    Q_PROPERTY(QString newNameError READ newNameError NOTIFY changed)
    Q_PROPERTY(QString newValueError READ newValueError NOTIFY changed)

    // The entries of one data set, newest first: place, when, value and from.
    Q_PROPERTY(QString listed READ listed NOTIFY changed) // the name of the data set
    Q_PROPERTY(QString listedKey READ listedKey NOTIFY changed)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(int moreEntries READ moreEntries NOTIFY changed) // that are not in the list yet

public:
    LogModel(std::function<const basset::Project *()> project, std::function<bool(const basset::Project &)> save,
             std::function<const basset::Library &()> library, std::function<bool(const basset::Library &)> saveLibrary,
             std::function<bool(const QString &)> isInMyData, std::function<void(const QString &)> eraseUnused,
             QObject *parent = nullptr);

    QString date() const;
    QString time() const;
    QString dateError() const { return m_dateError; }
    QString timeError() const { return m_timeError; }
    bool isNow() const { return !m_when; }
    QString showing() const { return m_showing; }
    void setShowing(const QString &showing);
    bool fromEntries() const { return m_fromEntries; }
    void setFromEntries(bool from) { m_fromEntries = from; }
    QVariantList things() const;
    // When the entry is for, in a few words. Call it again as time goes by.
    Q_INVOKABLE QString whenText() const;
    QVariantMap saved() const;
    QVariantList sources() const;
    QVariantMap spanErrors() const { return m_spanErrors; }
    QVariantMap conflict() const;
    QString newNameError() const { return m_newNameError; }
    QString newValueError() const { return m_newValueError; }
    QString listed() const;
    QString listedKey() const { return m_listed; }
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
    // Starts something new with its first entry. `way` is yesno, scale, count, number or note.
    // Several of a number on one day are added up if `addUp` says so, or averaged.
    Q_INVOKABLE bool create(const QString &name, const QString &way, const QString &unit, const QString &value,
                            bool addUp = false);
    // Saves a span of dates, for the thing with that key or, without a key, for something new
    // with that name. Without a last day it is still going. If the thing has a span that is
    // still going, this ends it, and `first` does not matter.
    Q_INVOKABLE bool logSpan(const QString &key, const QString &name, const QString &first, const QString &last);
    // Whether numbers with that name and unit most likely add up.
    Q_INVOKABLE static bool addsUp(const QString &name, const QString &unit);
    // What yes and no would be called for something with that name.
    Q_INVOKABLE static QStringList answersFor(const QString &name);
    bool isOneTap(const basset::DataSet &set) const;
    Q_INVOKABLE void setOneTap(const QString &key, bool oneTap);
    // Whether to say that an entry added to data from there stays in this app.
    Q_INVOKABLE void setReminds(const QString &source, bool reminds);
    // Changes how a thing is logged, to yesno, levels or scale.
    Q_INVOKABLE void setWay(const QString &key, const QString &way);

    // Lists the entries of a data set. Returns whether there is one.
    bool list(const QString &key);
    Q_INVOKABLE void showMore();
    // An entry in the list, for correcting: way, options, yes, no, date, time and
    // value. `lacksLevel` says that it was logged as yes or no in data with levels.
    Q_INVOKABLE QVariantMap entry(int place) const;
    // Returns what is wrong, as date, time or value. Nothing if it was saved.
    Q_INVOKABLE QVariantMap correct(int place, const QString &date, const QString &time, const QString &value);
    Q_INVOKABLE void remove(int place);

    // A value, a date and a time of day the way the screens show them.
    static QString shown(const basset::Reading &reading, const std::string &text);
    static QString fullDate(const basset::When &when);
    static QString clockTime(const basset::When &when);
    // A day the way the user writes it, and back. `error` says what is wrong, if anything is.
    static QString dayText(basset::Day day);
    static std::optional<basset::Day> readDay(const QString &date, basset::Day today, QString &error);

    // Forgets what is on the screen.
    void clear();
    void refresh() { emit changed(); }
    void setHealthSaver(const HealthSaver *saver) { m_healthSaver = saver; }
    void setClock(std::function<QDateTime()> clock) { m_clock = std::move(clock); } // for tests

signals:
    void changed();
    void whenChanged();
    void showingChanged();

private:
    // Everything that can be logged, in the order of the screen. Only this has to know where
    // data sets are kept.
    std::vector<const basset::DataSet *> sets() const;
    const basset::DataSet *find(const QString &key) const;
    basset::When now() const;
    // Reads what was typed. Nothing if something is wrong, which the errors then say.
    std::optional<basset::When> readWhen(const QString &date, const QString &time, QString &dateError,
                                         QString &timeError) const;
    // The text to keep for a value, or nothing and what is wrong with it.
    static std::optional<std::string> textFor(const basset::DataSet &set, const QString &value, QString &error);
    QString shown(const basset::When &when) const;
    // A span in words, such as "Dec 12, 2026 to Dec 19, 2026".
    static QString shownSpan(const basset::Record &record);
    QString nameError(const QString &name) const;
    QVariantMap saveCorrected(int place, const std::optional<basset::When> &when, const std::optional<std::string> &text,
                              const QString &dateError, const QString &timeError, const QString &valueError);
    // Adds something new to the project, with its first entry.
    bool start(basset::DataSet set, const basset::Record &record, const QString &text);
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
    std::function<const basset::Library &()> m_library;
    std::function<bool(const basset::Library &)> m_saveLibrary;
    // Whether My data has something with that name that this project could use.
    std::function<bool(const QString &)> m_isInMyData;
    // Forgets data that only had the entry that was taken back, by its id.
    std::function<void(const QString &)> m_eraseUnused;
    std::function<QDateTime()> m_clock;
    const HealthSaver *m_healthSaver = nullptr;
    QString m_showing;
    bool m_fromEntries = false;
    std::optional<basset::When> m_when; // nothing while it follows the clock
    QString m_date; // as typed
    QString m_time;
    QString m_dateError;
    QString m_timeError;
    QString m_errorKey;
    QString m_error;
    std::optional<Saved> m_saved;
    std::optional<std::pair<QString, basset::Record>> m_conflict;
    QVariantMap m_spanErrors;
    QString m_newNameError;
    QString m_newValueError;
    QString m_listed; // the key of a data set
    int m_most = 0;
};
