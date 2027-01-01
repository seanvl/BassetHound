// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "trackpad.h"

#include <QCoreApplication>
#include <QWheelEvent>
#include <QWindow>

#include <cmath>

using namespace std::chrono_literals;

namespace {
constexpr auto silence = 100ms; // without a move for this long, the fingers rest
constexpr auto frame = 8ms;
constexpr qint64 recent = 80; // ms of moves that count for the speed
constexpr double slowing = 0.998; // what is left of the speed after each ms, as in Apple's own lists
constexpr double slowest = 0.03; // pixels per ms
}

Trackpad::Trackpad(QWindow *window)
    : QObject(window), m_window(window)
{
    m_silence.setSingleShot(true);
    m_silence.setInterval(silence);
    m_frames.setTimerType(Qt::PreciseTimer);
    m_frames.setInterval(frame);
    connect(&m_silence, &QTimer::timeout, this, &Trackpad::stop);
    connect(&m_frames, &QTimer::timeout, this, &Trackpad::glide);
    window->installEventFilter(this);
}

bool Trackpad::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::Wheel: {
        const auto &wheel = static_cast<const QWheelEvent &>(*event);
        // The events this class sends, and those of a Mac, have a phase.
        if (wheel.phase() != Qt::NoScrollPhase)
            break;
        follow(wheel);
        event->accept();
        return true;
    }
    case QEvent::TouchBegin:
    case QEvent::MouseButtonPress:
        stop();
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

void Trackpad::follow(const QWheelEvent &event)
{
    const qint64 time = qint64(event.timestamp());
    // Qt rounds both to whole numbers, and there are two of these for each pixel.
    const QPointF distance = QPointF(event.angleDelta()) / 2;
    if (distance.isNull()) {
        // A slanted move comes with an empty second event, for very old programs.
        // Any other empty one is the fingers that lift.
        if (!m_secondHalf && m_state == State::Following)
            lift(time);
        m_secondHalf = false;
        return;
    }
    m_secondHalf = distance.x() != 0 && distance.y() != 0;

    if (m_state == State::Gliding)
        stop();
    m_eventTime = time;
    m_clock.start();
    if (m_state == State::Still) {
        m_state = State::Following;
        m_position = event.position();
        m_globalPosition = event.globalPosition();
        m_modifiers = event.modifiers();
        m_device = event.pointingDevice();
        m_moves.clear();
        m_rest = {};
        send(Qt::ScrollBegin, {}, 3);
        // A Flickable takes two moves to notice that they are for it, and drops those.
        // One click of a mouse wheel can be a single move, so these two are extra.
        const QPointF step = std::abs(distance.x()) > std::abs(distance.y())
            ? QPointF(std::copysign(1, distance.x()), 0) : QPointF(0, std::copysign(1, distance.y()));
        send(Qt::ScrollUpdate, step, 2);
        send(Qt::ScrollUpdate, step, 1);
    }
    m_moves.append({time, distance});
    while (m_moves.first().time < time - recent)
        m_moves.removeFirst();
    m_silence.start();
    send(Qt::ScrollUpdate, distance);
}

void Trackpad::lift(qint64 time)
{
    // The first move only says when the others started.
    const qint64 took = m_moves.last().time - m_moves.first().time;
    QPointF distance;
    for (qsizetype i = 1; i < m_moves.size(); ++i)
        distance += m_moves[i].distance;
    m_speed = took > 0 && time - m_moves.last().time < recent ? distance / double(took) : QPointF();
    if (std::hypot(m_speed.x(), m_speed.y()) <= slowest) {
        stop();
        return;
    }
    m_silence.stop();
    m_state = State::Gliding;
    m_eventTime = time;
    m_clock.start();
    m_glided = 0;
    m_frames.start();
}

void Trackpad::glide()
{
    const qint64 now = m_clock.elapsed();
    const double left = std::pow(slowing, double(now - m_glided));
    m_glided = now;
    // The distance while the speed falls from m_speed to m_speed * left.
    const QPointF distance = m_speed * ((left - 1) / std::log(slowing));
    m_speed *= left;
    send(Qt::ScrollMomentum, distance);
    if (std::hypot(m_speed.x(), m_speed.y()) <= slowest)
        stop();
}

void Trackpad::stop()
{
    if (m_state == State::Still)
        return;
    m_state = State::Still;
    m_silence.stop();
    m_frames.stop();
    send(Qt::ScrollEnd);
}

void Trackpad::send(Qt::ScrollPhase phase, QPointF distance, int earlier)
{
    m_rest += distance;
    const QPoint pixels(int(m_rest.x()), int(m_rest.y()));
    m_rest -= pixels;
    if (pixels.isNull() && (phase == Qt::ScrollUpdate || phase == Qt::ScrollMomentum))
        return;
    const QPointingDevice *device = m_device ? m_device.data() : QPointingDevice::primaryPointingDevice();
    QWheelEvent event(m_position, m_globalPosition, pixels, pixels * 2, Qt::NoButton, m_modifiers, phase,
                      false, Qt::MouseEventSynthesizedBySystem, device);
    // A Flickable ignores a second event at the same time.
    event.setTimestamp(quint64(m_eventTime + m_clock.elapsed() - earlier));
    QCoreApplication::sendEvent(m_window, &event);
}
