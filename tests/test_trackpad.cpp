// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Two fingers on an iPad's trackpad, with the events that Qt sends for them on iOS.

#include "trackpad.h"

#include <QElapsedTimer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QWheelEvent>

#include <memory>

class TestTrackpad : public QObject
{
    Q_OBJECT

    QQmlEngine m_engine;
    std::unique_ptr<QObject> m_root;
    QQuickWindow *m_window = nullptr;
    QElapsedTimer m_clock;
    qint64 m_time = -1; // when the next event happens, if the pace of the machine must not matter

    double down() const { return m_window->property("down").toDouble(); }
    double across() const { return m_window->property("across").toDouble(); }

    // As in handleScroll of Qt's quiview.mm, which rounds to whole numbers.
    void event(QPointF move, QPointF at = {200, 500})
    {
        const QPoint pixels(int(move.x()), int(move.y()));
        const QPoint angle(int(move.x() * 2), int(move.y() * 2));
        const auto send = [&](QPoint pixels, QPoint angle) {
            QWheelEvent wheel(at, at, pixels, angle, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            wheel.setTimestamp(quint64(m_time < 0 ? m_clock.elapsed() : m_time) + 1000);
            QCoreApplication::sendEvent(m_window, &wheel);
        };
        send(pixels, angle);
        if ((angle.x() == 0) == (angle.y() == 0))
            send({}, {});
    }
    void moves(int count, QPointF move, QPointF at = {200, 500})
    {
        for (int i = 0; i < count; ++i) {
            event(move, at);
            QTest::qWait(8);
        }
    }
    void lift() { event({}); }

private slots:
    void init()
    {
        QQmlComponent component(&m_engine);
        component.setData(R"(
            import QtQuick
            Window {
                property alias down: page.contentY
                property alias across: row.contentX
                width: 400; height: 600; visible: true
                Flickable {
                    id: page
                    anchors.fill: parent
                    contentHeight: 20000
                    flickableDirection: Flickable.VerticalFlick
                    boundsBehavior: Flickable.StopAtBounds
                    Flickable {
                        id: row
                        width: 400; height: 200
                        contentWidth: 5000; contentHeight: 200
                        flickableDirection: Flickable.HorizontalFlick
                        boundsBehavior: Flickable.StopAtBounds
                    }
                }
            })", QUrl());
        m_root.reset(component.create());
        QVERIFY2(m_root, qPrintable(component.errorString()));
        m_window = qobject_cast<QQuickWindow *>(m_root.get());
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        new Trackpad(m_window);
        m_clock.start();
        m_time = -1;
    }

    void pageFollowsTheFingers()
    {
        moves(50, {0, -4});
        QVERIFY2(std::abs(down() - 200) < 2, qPrintable(QString::number(down())));
        moves(25, {0, 4});
        QVERIFY2(std::abs(down() - 100) < 2, qPrintable(QString::number(down())));
    }

    void slowAndSlantedMovesCount()
    {
        moves(60, {0, -0.5});
        QVERIFY2(std::abs(down() - 30) < 2, qPrintable(QString::number(down())));
        moves(40, {-1, -5});
        QVERIFY2(std::abs(down() - 230) < 2, qPrintable(QString::number(down())));
    }

    void pageGlidesOnAndStops()
    {
        // A slow machine sends the moves later, which would make these fingers slower.
        for (m_time = 0; m_time < 160; m_time += 8)
            moves(1, {0, -8});
        lift();
        const double lifted = down();
        QTRY_VERIFY(down() > lifted + 150);
        QTest::qWait(2200);
        const double stopped = down();
        QTest::qWait(100);
        QCOMPARE(down(), stopped);
        QVERIFY2(stopped < lifted + 600, qPrintable(QString::number(stopped - lifted)));
    }

    void eachClickOfAMouseWheelCounts()
    {
        for (int click = 1; click <= 3; ++click) {
            event({0, -30});
            lift();
            QTest::qWait(150);
            QVERIFY2(std::abs(down() - 30 * click) < 2, qPrintable(QString::number(down())));
        }
    }

    void restingFingersDoNotGlide()
    {
        moves(20, {0, -8});
        QTest::qWait(200);
        lift();
        QTest::qWait(100);
        QVERIFY2(std::abs(down() - 160) < 2, qPrintable(QString::number(down())));
    }

    void touchStopsTheGlide()
    {
        moves(20, {0, -8});
        lift();
        QTest::qWait(50);
        std::unique_ptr<QPointingDevice> finger(QTest::createTouchDevice());
        QTest::touchEvent(m_window, finger.get()).press(0, QPoint(200, 300));
        const double touched = down();
        QTest::qWait(100);
        QCOMPARE(down(), touched);
        // A finger on the screen still drags the page.
        for (int y = 290; y >= 100; y -= 10) {
            QTest::touchEvent(m_window, finger.get()).move(0, QPoint(200, y));
            QTest::qWait(8);
        }
        QVERIFY(down() > touched + 100);
        QTest::touchEvent(m_window, finger.get()).release(0, QPoint(200, 100));
    }

    void newMoveStopsTheGlide()
    {
        moves(20, {0, -8});
        lift();
        QTest::qWait(50);
        const double before = down();
        moves(10, {0, 2});
        QVERIFY2(std::abs(down() - (before - 20)) < 2, qPrintable(QString::number(down() - before)));
    }

    void pageStaysWithinItsEnds()
    {
        moves(10, {0, 20});
        lift();
        QTest::qWait(100);
        QCOMPARE(down(), 0.0);
        moves(1, {0, -30000});
        QTest::qWait(150);
        QCOMPARE(down(), 20000.0 - 600);
    }

    void listInAPageMovesSideways()
    {
        moves(30, {-4, 0}, {200, 100});
        QVERIFY2(std::abs(across() - 120) < 2, qPrintable(QString::number(across())));
        QCOMPARE(down(), 0.0);
        QTest::qWait(150); // another gesture
        moves(30, {0, -4}, {200, 100});
        QVERIFY2(std::abs(down() - 120) < 2, qPrintable(QString::number(down())));
        QVERIFY2(std::abs(across() - 120) < 2, qPrintable(QString::number(across())));
    }

    // The window can close in the middle of it.
    void windowCloses()
    {
        moves(5, {0, -8});
        lift();
        m_root.reset();
        QTest::qWait(50);
    }
};

QTEST_MAIN(TestTrackpad)
#include "test_trackpad.moc"
