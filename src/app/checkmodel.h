// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "health.h"
#include "healthreader.h"
#include "refresh.h"

#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>

// Checking for new data in Apple Health: what will be added, and the questions about the rest.
// It never changes a project itself. QML calls it App.check.
class CheckModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(bool nothingNew READ nothingNew NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    // What can't be decided here: title, text, yes, no and answer, which is 1 for yes, 0 for
    // no and -1 without one.
    Q_PROPERTY(QVariantList questions READ questions NOTIFY changed)
    Q_PROPERTY(int unanswered READ unanswered NOTIFY changed)
    // What Health has that the project doesn't, or empty.
    Q_PROPERTY(QString others READ others NOTIFY changed)

public:
    // `all` gives every project, because others can use the same data.
    CheckModel(std::function<const basset::Project *()> project, std::function<QList<basset::Project>()> all,
               QObject *parent = nullptr);

    // What the project has from Health. Nothing if it has nothing from there.
    static std::optional<HealthReader::Kinds> kindsIn(const basset::Project &project);

    // Compares what Health has with the project. False if there is nothing to read.
    // `missing` are those that this app saved there, and that are gone.
    bool read(const basset::HealthRecords &records, const std::set<std::string> &missing = {});
    bool nothingNew() const { return m_refresh.nothingNew(); }
    QString text() const;
    QVariantList questions() const;
    int unanswered() const;
    QString others() const;
    Q_INVOKABLE void answer(int question, bool yes);
    // The project with what Health says now about when medications are due, and nothing else new.
    // Nothing if that did not change.
    std::optional<basset::Project> withPlans() const;
    // The project with the new data in it, for saving.
    std::optional<basset::Project> finished() const;

signals:
    void changed();

private:
    std::function<const basset::Project *()> m_project;
    std::function<QList<basset::Project>()> m_all;
    basset::Refresh m_refresh;
};
