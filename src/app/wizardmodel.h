// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "picklist.h"
#include "groupsmodel.h"
#include "tidymodel.h"

// The questions after something was read for an import, one at a time. A question is only there
// if its answer makes a difference, and the usual answer is picked already. What to do with the
// columns is asked through TidyModel, which still does the import. QML calls it App.wizard.
//
// After the import, the chart lists the answers, and the user can change them from there.
class WizardModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // The question on the screen: "date", "repeats", "changed", "goal", "good" or "kinds".
    Q_PROPERTY(QString step READ step NOTIFY changed)
    Q_PROPERTY(int number READ number NOTIFY changed) // from 1
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    // What to choose from: key, text, hint, chosen and isUsual. One with `picks` stands for many
    // alike, and when it is chosen, `picks` of this has them.
    Q_PROPERTY(QVariantList options READ options NOTIFY changed)
    Q_PROPERTY(PickList *picks READ picks CONSTANT)
    Q_PROPERTY(bool picking READ isPicking NOTIFY changed) // whether that is to be seen
    Q_PROPERTY(QString pickTitle READ pickTitle NOTIFY changed)
    // Whether it has an answer. Some questions have no usual one.
    Q_PROPERTY(bool ready READ isReady NOTIFY changed)
    // Whether the user groups the levels of mood right now, with App.groups.
    Q_PROPERTY(bool grouping READ isGrouping NOTIFY changed)
    // Whether this is about an answer that was given before.
    Q_PROPERTY(bool changing READ isChanging NOTIFY changed)
    // After an import: what came from where, and the answers as step, question, answer and canChange.
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    // Whether to say so on the chart. Closing that keeps the answers.
    Q_PROPERTY(bool isNews READ isNews NOTIFY changed)
    Q_PROPERTY(QVariantList answers READ answers NOTIFY changed)

public:
    // `project` gives the open project, or null. The others have to outlive this.
    WizardModel(TidyModel &tidy, GroupsModel &groups, std::function<const basset::Project *()> project,
                QObject *parent = nullptr);

    QString step() const { return m_step; }
    int number() const { return int(steps().indexOf(m_step)) + 1; }
    int count() const { return int(steps().size()); }
    QString title() const;
    QString text() const;
    QVariantList options() const;
    PickList *picks() { return &m_picks; }
    bool isPicking() const { return !m_picking.isEmpty(); }
    QString pickTitle() const;
    bool isReady() const;
    bool isGrouping() const { return m_step == QStringLiteral("good") && m_good == QStringLiteral("groups"); }
    bool isChanging() const { return m_mode == Changing; }
    bool isImporting() const { return m_mode == Importing; }
    QString summary() const { return m_mode == Answered ? m_summary : QString(); }
    bool isNews() const { return m_isNews && !m_summary.isEmpty(); }
    Q_INVOKABLE void closeNews();
    QVariantList answers() const;

    Q_INVOKABLE void choose(const QString &key);

    // Starts with what TidyModel has read. False if there is nothing to ask.
    bool start();
    // Takes the answer on the screen and goes on. False after the last question.
    bool next();
    // False before the first one.
    bool back();
    // Puts the answers in the project that TidyModel finished, or that is open.
    void putIn(basset::Project &project) const;
    // The import is saved, and the chart shows. Call this before TidyModel lets go of the file.
    void imported(int things);
    // Asks one of the questions again, and goes back to the chart after that.
    bool change(const QString &step);
    void stopChanging(bool isSaved);
    // Forgets everything, such as for another project.
    void clear();

signals:
    void changed();

private:
    enum Mode { Off, Importing, Answered, Changing };

    QStringList steps() const;
    // The mood that the chart opens on, if the questions about mood are about it.
    const std::optional<basset::DataSet> &mood() const;
    int daysWithBothKinds() const;
    // What the project shows now, as the key of an answer.
    QString goodNow(const basset::Project &project) const;
    static QString kindsNow(const basset::Project &project);
    QString answerTo(const QString &step) const;
    QVariantList goalOptions() const;
    QVariantList goals() const;
    QString chosenGoal() const;
    bool isMany(const QString &what) const; // what a goal starts with
    QVariantList picksNow() const;
    void showPicks(); // those that go with the answer
    bool accept(); // false if something has to change first

    TidyModel &m_tidy;
    GroupsModel &m_groups;
    std::function<const basset::Project *()> m_project;
    Mode m_mode = Off;
    QString m_step;
    QStringList m_answered;
    QVariantList m_goals; // after the import, with the ids of the saved data sets
    QString m_goal;
    QString m_goalBefore; // while it changes
    QString m_good;
    QString m_kinds;
    bool m_useNew = true;
    QString m_grouped; // the key of the mood that App.groups started with
    PickList m_picks;
    QString m_picking; // what those start with
    QString m_summary;
    bool m_isNews = false;
    mutable std::optional<basset::DataSet> m_mood;
    mutable bool m_moodIsKnown = false;
};
