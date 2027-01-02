// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "columnsmodel.h"
#include "health.h"
#include "importer.h"
#include "projectstore.h"

#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <memory>

// The tidy-up screen: how a new file, or the data a project already has, is read.
// It never changes a project itself. QML calls it App.tidy.
class TidyModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(ColumnsModel *columns READ columns CONSTANT)
    Q_PROPERTY(bool importing READ isImporting NOTIFY changed)
    // What is being imported came from the health app, not from a file.
    Q_PROPERTY(bool fromHealth READ fromHealth NOTIFY changed)
    // Everything in the file is in the project already.
    Q_PROPERTY(bool nothingNew READ nothingNew NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(QVariantList dateColumns READ dateColumns NOTIFY changed)
    Q_PROPERTY(QVariantList otherColumns READ otherColumns NOTIFY changed)
    Q_PROPERTY(int dateColumn READ dateColumn WRITE setDateColumn NOTIFY changed)
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    Q_PROPERTY(QStringList dateOrders READ dateOrders NOTIFY changed)
    Q_PROPERTY(int dateOrder READ dateOrder WRITE setDateOrder NOTIFY changed)
    // The question about the same amount twice at one time, or empty if it doesn't matter.
    Q_PROPERTY(QString repeats READ repeats NOTIFY changed)
    // The answer: 1 if both count, 0 if it is the same one, and -1 while the user has not said.
    Q_PROPERTY(int repeatsCount READ repeatsCount WRITE setRepeatsCount NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList mainChoices READ mainChoices NOTIFY changed)
    // What the user can say they want to find out: key, text and name. It decides what the chart
    // opens on, and what is on it.
    Q_PROPERTY(QVariantList goals READ goals NOTIFY changed)
    Q_PROPERTY(QString goal READ goal WRITE setGoal NOTIFY changed)
    Q_PROPERTY(QString goalText READ goalText NOTIFY changed)
    Q_PROPERTY(QString mainKey READ mainKey WRITE setMainKey NOTIFY changed)

public:
    // `project` gives the open project, or null. The store has to outlive this.
    TidyModel(const ProjectStore &store, std::function<const basset::Project *()> project,
              QObject *parent = nullptr);

    ColumnsModel *columns() { return &m_columns; }
    bool isImporting() const { return bool(m_draft); }
    bool fromHealth() const { return m_draft && m_fromHealth; }
    QString fileName() const { return m_fileName; }
    bool nothingNew() const;
    QString text() const;
    // The columns that hold usable dates, as name, first values and how many are blank.
    QVariantList dateColumns() const;
    // A few of the other columns, to show next to the dates.
    QVariantList otherColumns() const;
    // The position in dateColumns() of the one in use, or -1 if the user still has
    // to choose.
    int dateColumn() const;
    void setDateColumn(int choice);
    QString dateText() const;
    QStringList dateOrders() const;
    int dateOrder() const;
    void setDateOrder(int order);
    QString repeats() const;
    int repeatsCount() const;
    void setRepeatsCount(int count);
    QString error() const { return m_error; }
    QVariantList mainChoices() const;
    QString mainKey() const;
    void setMainKey(const QString &key);
    QVariantList goals() const;
    QString goal() const { return m_goal; }
    void setGoal(const QString &key);
    QString goalText() const; // what the choice does
    // After finished(): what to put on the chart for it, as the key of a layer, or nothing.
    QString goalLayer() const { return m_goalLayer; }

    // What a mood of the draft will hold once it is in the project, before that is saved. `key` is one of
    // mainChoices(). Nothing if it isn't a mood, or if the project has it already.
    std::optional<basset::DataSet> newMood(const QString &key) const;
    // After finished(): the id of the data set that a column went into.
    QString savedKey(const QString &key) const { return m_savedKeys.value(key, key); }
    // The columns where the file has other values than the ones that are there, as their rows.
    QList<int> changedRows() const;

    // Reads a file to import. Returns false if something in it is wrong.
    bool read(const QUrl &file);
    // The same for what the health app gave, or for why it gave nothing.
    bool read(const basset::HealthRecords &records, const QString &error);
    // Shows how the project's own data is read.
    void showSaved();
    // Whether the user changed how the project's own data is read, and that it is saved now.
    bool hasChanges() const { return !m_draft && m_columns.isTouched(); }
    void saved();
    // Shows one of them anew, after it was changed. What was typed for the others stays.
    void showAgain(const basset::DataSet &set);
    // Shows the app's guesses for the file, without anything that the user changed.
    void showDraft();
    // The project with what is on the screen in it, for saving. Nothing if something
    // there or in the file has to be corrected first.
    std::optional<basset::Project> finished();
    // Lets go of the file.
    void stop();
    // The same, when the user turns back.
    void cancel();

signals:
    void changed();
    // The file can't be imported. `problem` says why, for ProblemDialog.qml.
    void rejected(const QVariantMap &problem);

private:
    // Takes a draft that has been read, unless something in it is wrong.
    bool take(const QString &name, basset::ImportDraft draft, const basset::FileError &error);
    QStringList takenNames() const;
    void setError(const QString &error);
    // Compares the draft with what the project has, and with the rest of My data.
    void findMatches();
    // The data set that a column goes with. It can be one that the project does not use yet.
    const basset::DataSet &matched(size_t column) const;
    bool isElsewhere(size_t column) const; // in My data, but not in the project
    void putMatches(QList<ColumnsModel::Column> &columns) const;
    // The name of a column of the draft and what its first rows hold.
    QVariantMap preview(size_t column) const;
    static ColumnsModel::Column columnFor(const basset::DataSet &set);
    // What there is to know about the doses in a column, if it can be a medication.
    static QVariantMap dosesIn(const std::vector<basset::Record> &records, const ColumnsModel::Column &column);
    // What the health app gave for a column of the draft, in plain words.
    QString aboutHealth(size_t column) const;
    // Whether a column of the draft gets a panel of its own.
    bool isData(size_t column) const;
    void reject(const QString &fileName, const QString &title, const QString &fix);
    void reject(const std::vector<basset::Problem> &problems);

    const ProjectStore &m_store;
    std::function<const basset::Project *()> m_project;
    ColumnsModel m_columns;
    std::unique_ptr<basset::ImportDraft> m_draft;
    // While importing: what the project can choose from My data, and does not use yet.
    std::vector<basset::DataSet> m_others;
    // For each column of the draft. The places of `m_others` come after the project's own.
    std::vector<std::optional<basset::Match>> m_matches;
    QString m_fileName; // of the draft
    bool m_fromHealth = false; // the draft
    QString m_error;
    QString m_mainKey;
    QString m_goal;
    QString m_goalLayer;
    QHash<QString, QString> m_savedKeys;
};
