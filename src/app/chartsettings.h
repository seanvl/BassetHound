// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QObject>
#include <QSettings>
#include <QtQml/qqmlregistration.h>

// How this device draws every chart. It is in a small file of its own next to My data, so
// it is no part of a project, and losing it loses nothing that the user recorded.
class ChartSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Part of AppModel")

    // Whether levels of mood that no day reached take less room.
    Q_PROPERTY(bool compact READ isCompact WRITE setCompact NOTIFY changed)

public:
    explicit ChartSettings(const QString &folder, QObject *parent = nullptr);

    bool isCompact() const { return m_compact; }
    void setCompact(bool compact);

signals:
    void changed();
    // The chart did change, but the next start of the app will not know about it.
    void notSaved(const QString &why);

private:
    QSettings m_file;
    bool m_compact = false;
};
