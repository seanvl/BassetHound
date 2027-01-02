// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "keyboard.h"

#include <QGuiApplication>
#include <QInputMethod>

#include <algorithm>
#include <utility>

using namespace std::chrono_literals;

namespace {
constexpr qreal above = 30; // room for the label of a field
constexpr qreal below = 24; // Qt itself wants the cursor 20 away from the keyboard
}

#ifndef Q_OS_IOS
void watchKeyboard(QWindow *, QObject *, std::function<void(QRectF, QSizeF)>) {}
#endif

Keyboard::Keyboard(QObject *parent)
    : QObject(parent)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(30ms);
    m_later.setSingleShot(true);
    m_later.setInterval(260ms);
    connect(&m_soon, &QTimer::timeout, this, &Keyboard::show);
    connect(&m_later, &QTimer::timeout, this, &Keyboard::show);
}

void Keyboard::setWindow(QQuickWindow *window)
{
    if (window == m_window)
        return;
    if (m_window)
        m_window->disconnect(this);
    m_window = window;
    if (window) {
        connect(window, &QQuickWindow::activeFocusItemChanged, this, &Keyboard::follow);
        watchKeyboard(window, this, [this](const QRectF &keyboard, const QSizeF &size) { place(keyboard, size); });
    }
    follow();
    emit windowChanged();
}

qreal Keyboard::covered(const QRectF &keyboard, const QSizeF &window)
{
    // One that floats, or is split and moved up, leaves room around it, and the user can move it.
    const bool isDocked = !keyboard.isEmpty() && keyboard.bottom() >= window.height() - 1
        && keyboard.left() <= 1 && keyboard.right() >= window.width() - 1;
    return isDocked ? std::clamp(window.height() - keyboard.top(), 0.0, window.height()) : 0;
}

void Keyboard::place(const QRectF &keyboard, const QSizeF &window)
{
    const qreal covers = covered(keyboard, window);
    if (covers == m_covers)
        return;
    m_covers = covers;
    emit coversChanged();
    wait();
}

void Keyboard::follow()
{
    if (m_typing)
        m_typing->disconnect(this);
    QQuickItem *item = m_window ? m_window->activeFocusItem() : nullptr;
    m_typing = item && item->metaObject()->indexOfProperty("cursorRectangle") >= 0 ? item : nullptr;
    if (m_typing) {
        // A long text grows while it is typed.
        connect(m_typing, SIGNAL(cursorRectangleChanged()), this, SLOT(wait()));
        wait();
    }
}

void Keyboard::wait()
{
    if (m_covers > 0 && m_typing) {
        m_soon.start();
        m_later.start();
    }
}

void Keyboard::show()
{
    if (m_covers <= 0 || !m_typing)
        return;
    for (QQuickItem *list = m_typing->parentItem(); list; list = list->parentItem()) {
        if (!list->inherits("QQuickFlickable"))
            continue;
        const QRectF cursor = m_typing->mapRectToItem(list, m_typing->property("cursorRectangle").toRectF());
        QRectF wanted = m_typing->mapRectToItem(list, QRectF(0, 0, m_typing->width(), m_typing->height()));
        // All of the field and its label, or else only the line with the cursor.
        wanted.adjust(0, -above, 0, below);
        if (wanted.height() > list->height())
            wanted = cursor.adjusted(0, -below, 0, below);
        qreal move = 0;
        if (wanted.top() < 0 || m_typing->property("findsBelow").toBool() || wanted.height() > list->height())
            move = wanted.top();
        else if (wanted.bottom() > list->height())
            move = wanted.bottom() - list->height();
        if (move == 0)
            continue;
        const qreal start = list->property("originY").toReal() - list->property("topMargin").toReal();
        const qreal end = list->property("originY").toReal() + list->property("contentHeight").toReal()
            + list->property("bottomMargin").toReal() - list->height();
        const qreal now = list->property("contentY").toReal();
        list->setProperty("contentY", std::clamp(now + move, start, std::max(start, end)));
    }
    // Qt may have moved the whole window up before there was room. This puts it back.
    QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle);
}
