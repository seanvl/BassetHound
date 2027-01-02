// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "link.h"
#include "yesno.h"

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <set>

// Everything on the chart as yes or no for each day, on one shared scale. It finds the
// mixes and the days that broke a pattern, and lets the user move what counts as yes.
// QML calls it App.yesNo.
class YesNoModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // How many days to show, ending on the last one recorded. 0 shows them all.
    Q_PROPERTY(int days READ days WRITE setDays NOTIFY changed)
    // Alike days side by side, instead of in order of date.
    Q_PROPERTY(bool grouped READ isGrouped WRITE setGrouped NOTIFY changed)
    // How many rows fit under the main measure. It depends on the size of the window.
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY changed)
    // key, name, the names of both sides, rule and shortRule
    Q_PROPERTY(QVariantList rows READ rowList NOTIFY changed)
    Q_PROPERTY(QVariantMap answer READ answer NOTIFY changed) // verdict, sentence, more and rest
    // One row at a time against the first one, whatever the other rows say: name, note and
    // sides, which are the names and shares of both.
    Q_PROPERTY(QString comparisonsTitle READ comparisonsTitle NOTIFY changed)
    Q_PROPERTY(QVariantList comparisons READ comparisons NOTIFY changed)
    Q_PROPERTY(QString mixesTitle READ mixesTitle NOTIFY changed)
    Q_PROPERTY(QVariantList mixes READ mixList NOTIFY changed) // name, sides, count and share
    Q_PROPERTY(QVariantList against READ againstList NOTIFY changed) // day, date and values
    Q_PROPERTY(QString note READ note NOTIFY changed) // how to read it
    Q_PROPERTY(QString missing READ missing NOTIFY changed) // what is not in it, if anything
    // What the user tapped: a day, or a whole mix.
    Q_PROPERTY(int pickedMix READ pickedMix NOTIFY picked)
    Q_PROPERTY(QString pickedTitle READ pickedTitle NOTIFY picked)
    Q_PROPERTY(QString pickedText READ pickedText NOTIFY picked)
    // The days of the picked mix, the newest first: day, date, values and against.
    Q_PROPERTY(QVariantList pickedDays READ pickedDays NOTIFY picked)
    Q_PROPERTY(QString pickedDaysNote READ pickedDaysNote NOTIFY picked) // when those are not all
    // The row whose rule is being changed, and what there is to change.
    Q_PROPERTY(QString editing READ editing WRITE setEditing NOTIFY changed)
    Q_PROPERTY(QVariantMap editor READ editor NOTIFY changed)

public:
    struct Row
    {
        basset::ChartItem item;
        ChartLayer layer; // with all recorded days
        std::optional<basset::Reading> reading; // nothing for what the app looks up
        basset::YesRule rule; // complete, in the units that the layer is shown in
        basset::YesDays days;
        bool isTaken = false; // a medication whose sides the user gave no names
        QString takenName(bool taken) const; // what its sides are called then
    };

    // `project` gives the open project, or null, and `save` keeps a changed one.
    YesNoModel(std::function<const basset::Project *()> project,
               std::function<bool(const basset::Project &)> save, QObject *parent = nullptr);

    int days() const { return m_days; }
    void setDays(int days);
    bool isGrouped() const { return m_grouped; }
    void setGrouped(bool grouped);
    int limit() const { return m_limit; }
    void setLimit(int limit);
    QVariantList rowList() const;
    QVariantMap answer() const;
    QString comparisonsTitle() const;
    QVariantList comparisons() const;
    QString mixesTitle() const;
    QVariantList mixList() const;
    QVariantList againstList() const;
    QString note() const;
    QString missing() const;
    int pickedMix() const { return m_mix; }
    std::optional<basset::Day> pickedDay() const { return m_day; }
    QString pickedTitle() const;
    QString pickedText() const;
    QVariantList pickedDays() const;
    QString pickedDaysNote() const;
    QString editing() const { return m_editing; }
    void setEditing(const QString &key);
    QVariantMap editor() const;

    // For the chart.
    const std::vector<Row> &rows() const { return m_rows; }
    QString shareOfDays(const basset::Mix &mix) const; // "75% of 197 days were good"
    // One unusual day changes the share of so few days by several points.
    static bool isFew(int days) { return days < 30; }
    static QString daysText(int days); // "197 days", or "only 13 days"
    const basset::Mixes &mixes() const { return m_mixes; }
    // The name of one side of a row, such as "Cloudy".
    QString sideName(size_t row, bool yes) const;
    // How many of the days are a yes for the first row: "82%", or "82% good".
    QString shareOf(const basset::Mix &mix, bool withName) const;
    bool isAgainst(basset::Day day) const { return m_against.count(day) > 0; }
    basset::Day from() const { return m_from; }
    basset::Day to() const { return m_to; }

    Q_INVOKABLE void pickDay(int day);
    Q_INVOKABLE void pickMix(int mix); // or lets go of it, if it was picked already
    // Moves where yes starts, without saving until the user lets go.
    Q_INVOKABLE void tryFrom(double from);
    Q_INVOKABLE void saveFrom(double from);
    Q_INVOKABLE void setBelow(bool below);
    Q_INVOKABLE void toggleWord(const QString &word);
    // What the user calls the two sides. An empty name goes back to the suggested one.
    Q_INVOKABLE void setYesName(const QString &name);
    Q_INVOKABLE void setNoName(const QString &name);
    Q_INVOKABLE void useSuggested();

    // Reads the project again.
    void refresh();

signals:
    void changed();
    void picked();

private:
    // How one row goes with the first one.
    struct Found
    {
        const Row *row;
        std::vector<basset::Group> groups; // no, then yes
        basset::Answer answer;
    };
    std::vector<Found> findEach() const;
    std::vector<std::pair<QString, basset::Group>> findDoses(const Row &row) const;
    Row rowFor(const basset::Project &project, const basset::ChartItem &item) const;
    void read();
    void compare();
    const Row *edited() const;
    basset::YesRule savedRule() const; // of the row that is being changed
    bool saveRule(const basset::YesRule &rule);
    QString mixName(const basset::Mix &mix) const;
    QString valuesOn(basset::Day day) const;

    std::function<const basset::Project *()> m_project;
    std::function<bool(const basset::Project &)> m_save;
    int m_days = 182;
    bool m_grouped = true;
    int m_limit = 4;
    std::vector<Row> m_rows; // the main measure first
    QString m_notShown; // names of layers beyond the limit
    basset::Day m_from;
    basset::Day m_to;
    basset::Mixes m_mixes;
    std::set<basset::Day> m_against;
    int m_mix = -1;
    std::optional<basset::Day> m_day;
    QString m_editing;
    std::optional<double> m_tried; // where yes starts while the user moves it
};
