// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "healthwriter.h"
#include "library.h"
#include "projectstore.h"

#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <chrono>
#include <functional>
#include <map>
#include <set>

// Keeps the moods that the user logs here in the health app too, once they turn that on.
// They are saved in My data first, and stay there whatever the health app does.
// QML calls it App.healthSaver.
class HealthSaver : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    Q_PROPERTY(bool available READ available NOTIFY changed) // on this device
    Q_PROPERTY(bool on READ on NOTIFY changed)
    Q_PROPERTY(bool asking READ asking NOTIFY changed)
    // Why something could not be saved there, or empty.
    Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
    HealthSaver(ProjectStore &store, std::function<const basset::Library &()> library,
                std::function<bool(const basset::Library &)> saveLibrary, QObject *parent = nullptr);
    void setWriter(std::unique_ptr<HealthWriter> writer);
    // How long the health app may stay silent before the user hears about it.
    void setPatience(std::chrono::milliseconds patience) { m_patience.setInterval(patience); }

    bool available() const { return bool(m_writer); }
    bool on() const { return available() && m_library().savesToHealth; }
    bool asking() const { return m_asking; }
    QString problem() const { return m_problem; }

    // Turning it on asks the user for permission first. It counts for what is logged from
    // then on.
    Q_INVOKABLE void setOn(bool on);

    // Whether what is logged there can go to the health app.
    static bool isForHealth(const basset::DataSet &set);

    // Goes around saving a project: first notes what has to happen in the health app, in
    // what is going to be saved, and then, once it is saved, has it done.
    basset::Project prepared(const basset::Project &project);
    void projectSaved();
    // Does what is waiting, if anything.
    void carryOn();

    // The ids of what this app has to do with in the health app.
    std::set<std::string> ids(const QString &project = {}) const;
    // Those that the health app should have by now.
    std::set<std::string> savedIds() const;

signals:
    void changed();

private:
    void takeAsked(bool allowed, const QString &error);
    void takeFinished(bool done, const QString &error);
    void tellSilence();
    void forEach(const std::function<void(const basset::Record &)> &take, const QString &project = {}) const; // that has a HealthLink

    ProjectStore &m_store;
    std::function<const basset::Library &()> m_library;
    std::function<bool(const basset::Library &)> m_saveLibrary;
    std::unique_ptr<HealthWriter> m_writer; // null without a health app
    bool m_asking = false;
    bool m_busy = false;
    QTimer m_patience;
    QString m_problem;
    std::set<std::string> m_gone; // in what is being saved
    std::set<std::string> m_back;
    std::map<std::string, int> m_sent; // versions that are on their way
    std::map<std::string, int> m_confirmed; // what the health app said it has, since the app started
    std::vector<std::string> m_sentGone;
};
