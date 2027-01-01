// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QPointingDevice>
#include <QTimer>

class QWheelEvent;
class QWindow;

// Makes two fingers on an iPad's trackpad scroll as they do on a Mac. Qt reports
// them on iOS like the clicks of a mouse wheel, without saying when they start and
// stop. A Flickable then restarts an animation with each small move, and gets only a
// part of the way. This turns them into the events that Qt sends on a Mac: the page
// follows the fingers, and glides on when they lift.
class Trackpad : public QObject
{
    Q_OBJECT

public:
    // Works for as long as the window exists.
    explicit Trackpad(QWindow *window);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class State { Still, Following, Gliding };
    struct Move { qint64 time; QPointF distance; };

    void follow(const QWheelEvent &event);
    void lift(qint64 time);
    void glide();
    void stop();
    void send(Qt::ScrollPhase phase, QPointF distance = {}, int earlier = 0);

    QWindow *m_window;
    State m_state = State::Still;
    QTimer m_silence;
    QTimer m_frames;
    QElapsedTimer m_clock; // since the last event from the system
    qint64 m_eventTime = 0; // when that was, in ms
    qint64 m_glided = 0; // ms of the glide that are done
    QList<Move> m_moves; // the latest ones, for the speed when the fingers lift
    QPointF m_speed; // in pixels per ms
    QPointF m_rest; // what is left after rounding to whole pixels
    bool m_secondHalf = false;

    // Where and how the fingers started.
    QPointF m_position;
    QPointF m_globalPosition;
    Qt::KeyboardModifiers m_modifiers;
    QPointer<const QPointingDevice> m_device;
};
