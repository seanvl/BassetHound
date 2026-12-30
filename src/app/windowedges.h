// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QtQml/qqmlregistration.h>

// How far to keep text from each edge of the window, so that a phone's status
// bar and rounded corners don't cover it. Zero on a computer, and before Qt 6.9.
class WindowEdges : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY changed)
    Q_PROPERTY(int top READ top NOTIFY changed)
    Q_PROPERTY(int bottom READ bottom NOTIFY changed)
    Q_PROPERTY(int left READ left NOTIFY changed)
    Q_PROPERTY(int right READ right NOTIFY changed)

public:
    using QObject::QObject;

    QQuickWindow *window() const { return m_window; }
    void setWindow(QQuickWindow *window)
    {
        m_window = window;
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        if (window)
            connect(window, &QWindow::safeAreaMarginsChanged, this, &WindowEdges::changed);
#endif
        emit changed();
    }

    int top() const { return margins().top(); }
    int bottom() const { return margins().bottom(); }
    int left() const { return margins().left(); }
    int right() const { return margins().right(); }

signals:
    void changed();

private:
    QMargins margins() const
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        if (m_window)
            return m_window->safeAreaMargins();
#endif
        return {};
    }

    QPointer<QQuickWindow> m_window;
};
