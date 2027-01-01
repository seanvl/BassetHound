// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"
#include "series.h"

#include <QDate>
#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// What the user remembers and did not record: writing it down, showing it as background, and
// counting one of them in one comparison. Counting is never saved, and ends as soon as the
// user leaves the chart. QML calls it App.memory.
class MemoryModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // What its screen shows: "one", "form" or "question".
    Q_PROPERTY(QString step READ step NOTIFY changed)
    // Where the user goes back to from there: "chart", "tidy" or "log".
    Q_PROPERTY(QString from READ from NOTIFY changed)
    // All of them: key, text, dates, about, shown, onlyHere and day, the last day it is known for.
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    // Those that are still going, and that the user did not confirm today.
    Q_PROPERTY(QVariantList open READ openItems NOTIFY changed)
    // The one on the screen, like one of the items.
    Q_PROPERTY(QVariantMap one READ one NOTIFY changed)
    // Why it can't be counted in a comparison, or empty.
    Q_PROPERTY(QString whyNot READ whyNot NOTIFY changed)
    // What counting it would compare: inside, others and leftOut.
    Q_PROPERTY(QVariantMap question READ question NOTIFY changed)
    // What is in the form: key, text, first, last, stillGoing, about and onlyHere.
    Q_PROPERTY(QVariantMap form READ form NOTIFY formChanged)
    Q_PROPERTY(QVariantMap errors READ errors NOTIFY formChanged) // text, first and last
    Q_PROPERTY(QVariantList aboutChoices READ aboutChoices NOTIFY formChanged) // key and name
    // The one that the answer on the chart counts now, or empty.
    Q_PROPERTY(QString counting READ counting NOTIFY changed)
    Q_PROPERTY(QVariantMap answer READ answer NOTIFY changed)
    // What was just done, and whether it can be undone.
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // How many days the chart shows, as in MeasureChart.
    Q_PROPERTY(int days READ days WRITE setDays NOTIFY changed)

public:
    struct Source
    {
        std::function<const basset::Project *()> project; // the open one, or null
        std::function<bool(const basset::Project &)> save;
        // The days of the main measure on the chart, and how it is read.
        std::function<basset::Series(int)> series;
        std::function<basset::Reading()> reading;
        // The first and last day on the chart that shows now.
        std::function<std::optional<basset::DayRange>(int)> range;
        // Any data set in My data, also one that this project does not use.
        std::function<std::optional<basset::DataSet>(const std::string &)> data;
    };
    explicit MemoryModel(Source source, QObject *parent = nullptr);

    QString step() const { return m_step; }
    QString from() const { return m_from; }
    QVariantList items() const;
    QVariantList openItems() const;
    QVariantMap one() const;
    QString whyNot() const;
    QVariantMap question() const;
    QVariantMap form() const { return m_form; }
    QVariantMap errors() const { return m_errors; }
    QVariantList aboutChoices() const;
    QString counting() const { return m_counting; }
    QVariantMap answer() const;
    QString message() const { return m_message; }
    bool canUndo() const { return !m_deleted.isEmpty(); }
    int days() const { return m_days; }
    void setDays(int days);

    // Where its band goes: left and width, from 0 to 1, or else `outside` in words.
    Q_INVOKABLE QVariantMap place(const QString &key) const;
    // What is remembered about one day, in words. For a screen reader.
    QString on(basset::Day day) const;

    // `from` is the page to go back to.
    Q_INVOKABLE void show(const QString &key, const QString &from);
    Q_INVOKABLE void add(const QString &from);
    Q_INVOKABLE void change(); // the one on the screen
    Q_INVOKABLE void ask(); // whether to count it
    Q_INVOKABLE void back(); // to the step before, or to `from`

    // Puts something in the form.
    Q_INVOKABLE void enter(const QString &name, const QVariant &value);
    Q_INVOKABLE void enterLast(int days); // from that many days ago until today
    Q_INVOKABLE bool isLast(int days) const; // whether that is in the form
    Q_INVOKABLE bool save(); // false if something has to change first

    Q_INVOKABLE void stillTrue(const QString &key);
    Q_INVOKABLE void ended(const QString &key); // opens the form for the last day
    Q_INVOKABLE void setShown(bool shown); // the one on the screen
    Q_INVOKABLE void remove(); // the one on the screen
    Q_INVOKABLE void undo();

    // Counts the one on the screen in one answer, after the user read what that means.
    Q_INVOKABLE void count();
    Q_INVOKABLE void stopCounting();
    Q_INVOKABLE void clear(); // the message, and what is counted

    void refresh(); // reads the project again
    void startOver(); // for another project
    // For tests.
    void setClock(std::function<QDate()> today) { m_today = std::move(today); }

signals:
    void changed();
    void formChanged();
    // Another screen has to show: "memory", or what `from` was.
    void pageWanted(const QString &page);

private:
    const basset::Memory *find(const QString &key) const;
    QVariantMap described(const basset::Memory &memory) const;
    QString nameOf(const std::string &about) const;
    std::optional<basset::MemoryMatch> match(const basset::Memory &memory) const;
    bool keep(const basset::Memory &memory);
    void fill(const basset::Memory &memory);
    void goTo(const QString &step);
    void leave(const QString &message);
    basset::Day today() const;

    Source m_source;
    std::function<QDate()> m_today = &QDate::currentDate;
    QString m_step;
    QString m_from = QStringLiteral("chart");
    QString m_one;
    QVariantMap m_form;
    QVariantMap m_errors;
    QString m_counting;
    QString m_message;
    QString m_deleted; // what undo() brings back
    int m_days = 182;
};
