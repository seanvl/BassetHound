// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "overlap.h"

#include <QAbstractListModel>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <optional>

// The columns on the tidy-up screen: what the app guessed for each one, and
// what the user made of it.
class ColumnsModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

public:
    struct Column
    {
        QString key; // the id of a saved data set, or one made up for this screen
        basset::Reading reading;
        basset::ColumnFacts facts;
        QString nameError;
        QString scaleError;
        bool shown = true; // false for the column that holds the dates
        // What the health app gave, in plain words. Such a column needs few choices,
        // as the app knows what it is. Empty for anything else.
        QString about = {};

        // When importing: the data set in the project that this column goes with,
        // in words for the screen, and what to do about it. Empty if there is none.
        QVariantMap match = {};
        // For what may be a medication: text, doses, and unmarked, the days without a record.
        QVariantMap doses = {};
        int emptyDays = 0; // without a record, between the first and the last one
        bool wasMedication = false; // counted, because the user said it is something else
        // When importing: how many times of the file have more than one value.
        int several = 0;
        // The first value that is there twice at one time, in words, and whether the project
        // does not have all of its repeats yet.
        QString repeat = {};
        bool repeatIsNew = true;
        basset::Join join = basset::Join::Separate;
        bool isJoined() const
        {
            return join != basset::Join::Separate && reading.kind != basset::Kind::LeaveOut;
        }
    };

    enum Role { NameRole = Qt::UserRole, UnitRole, KindRole, CombineRole, CombinesRole, SeveralRole, LowRole, HighRole,
                WhyRole, KindsRole, NameErrorRole, ScaleErrorRole, KeyRole, MatchRole, JoinRole, AboutRole, IsMoodRole,
                DosesRole, ByDoseRole, UnmarkedRole, EmptyDaysRole, AsYesNoRole,
                // Doses that are counted, and spans of dates. How they are read is settled.
                WasMedicationRole, IsSpanRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void setName(int row, const QString &name);
    Q_INVOKABLE void setUnit(int row, const QString &unit);
    Q_INVOKABLE void setKind(int row, int kind);
    // Whether a mood or a number is shown as yes or no. Its records and scale stay.
    Q_INVOKABLE void setAsYesNo(int row, bool asYesNo);
    // Each dose of a medication apart, or all together.
    Q_INVOKABLE void setByDose(int row, bool byDose);
    Q_INVOKABLE void setUnmarked(int row, int unmarked);
    Q_INVOKABLE void setLeftOut(int row, bool leftOut);
    Q_INVOKABLE void setCombine(int row, int combine);
    Q_INVOKABLE void setJoin(int row, int join);
    Q_INVOKABLE void setScale(int row, const QString &low, const QString &high);

    const QList<Column> &columns() const { return m_columns; }
    void setColumns(const QList<Column> &columns);
    int rowOf(const QString &key) const; // or -1
    // Whether the user changed something since then, and that it is saved now.
    bool isTouched() const { return m_isTouched; }
    void setTouched(bool touched) { m_isTouched = touched; }
    // Takes one away. What was typed for the others stays.
    void remove(const QString &key);
    // Puts another one in the place of the one with the same key.
    void replace(const Column &column);

    // Marks every input that needs correcting. `taken` holds names already used
    // in the project. Returns true if nothing is wrong.
    bool validate(const QStringList &taken);

signals:
    void edited();

private:
    Column *at(int row);
    void changed(int row);

    QList<Column> m_columns;
    bool m_isTouched = false;
    QList<int> m_shown; // the position in m_columns of each row
};
