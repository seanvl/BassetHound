// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <functional>

// How much of the window the keyboard on a phone's or tablet's screen covers. Qt only makes
// sure that the cursor can be seen, and leaves buttons behind the keyboard, so the
// windows and pages of the app make room themselves. It also scrolls to what is typed in.
class Keyboard : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    // From the bottom of the window. Zero without a keyboard, and for one that floats.
    Q_PROPERTY(qreal covers READ covers NOTIFY coversChanged)

public:
    explicit Keyboard(QObject *parent = nullptr);

    QQuickWindow *window() const { return m_window; }
    void setWindow(QQuickWindow *window);
    qreal covers() const { return m_covers; }

    // Where the keyboard is in a window of this size, or nothing if there is none.
    void place(const QRectF &keyboard, const QSizeF &window);
    // How much that covers.
    static qreal covered(const QRectF &keyboard, const QSizeF &window);

signals:
    void windowChanged();
    void coversChanged();

private slots:
    void follow(); // what the user types in now
    void wait();
    void show();

private:
    QPointer<QQuickWindow> m_window;
    QPointer<QQuickItem> m_typing;
    QTimer m_soon; // once the page has its new size
    QTimer m_later; // once a window has stopped moving
    qreal m_covers = 0;
};

// Tells where the system's keyboard is, each time that changes. Only on iPhone and iPad.
// It stops when the owner goes away.
void watchKeyboard(QWindow *window, QObject *owner, std::function<void(QRectF, QSizeF)> tell);
