// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "keyboard.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

// Making room for the keyboard of a phone or tablet.
class TestKeyboard : public QObject
{
    Q_OBJECT

private slots:
    void covered_data()
    {
        QTest::addColumn<QRectF>("keyboard");
        QTest::addColumn<QSizeF>("window");
        QTest::addColumn<double>("covered");

        const QSizeF phone(390, 844);
        const QSizeF tablet(1180, 820);
        QTest::newRow("none") << QRectF() << phone << 0.0;
        QTest::newRow("open") << QRectF(0, 508, 390, 336) << phone << 336.0;
        QTest::newRow("going away, below the screen") << QRectF(0, 844, 390, 336) << phone << 0.0;
        QTest::newRow("on its side") << QRectF(0, 190, 844, 200) << QSizeF(844, 390) << 200.0;
        QTest::newRow("only the bar of an external keyboard") << QRectF(0, 751, 1180, 69) << tablet << 69.0;
        QTest::newRow("the same, with the rest below the screen") << QRectF(0, 751, 1180, 400) << tablet << 69.0;
        QTest::newRow("floating") << QRectF(700, 500, 320, 260) << tablet << 0.0;
        QTest::newRow("floating at the bottom") << QRectF(700, 560, 320, 260) << tablet << 0.0;
        QTest::newRow("split and moved up") << QRectF(0, 300, 1180, 260) << tablet << 0.0;
        QTest::newRow("window in the right half") << QRectF(-590, 420, 1180, 400) << QSizeF(590, 820) << 400.0;
        QTest::newRow("window that ends higher") << QRectF(-100, 420, 1180, 400) << QSizeF(600, 700) << 280.0;
        QTest::newRow("window above it") << QRectF(-100, 420, 1180, 400) << QSizeF(600, 400) << 0.0;
        QTest::newRow("larger than the window") << QRectF(-100, -20, 1180, 840) << QSizeF(600, 400) << 400.0;
    }
    void covered()
    {
        QFETCH(QRectF, keyboard);
        QFETCH(QSizeF, window);
        QTEST(Keyboard::covered(keyboard, window), "covered");
    }

    void scrollsToTheField()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            Window {
                property alias list: list
                property alias last: last
                property alias first: first
                property real covers: 0
                width: 300; height: 600; visible: true
                Flickable {
                    id: list
                    width: 300; height: 600 - covers; contentHeight: 2000
                    TextInput { id: first; y: 50; width: 300; height: 40 }
                    TextEdit { id: last; y: 500; width: 300; height: Math.max(80, implicitHeight) }
                }
            })", {});
        const std::unique_ptr<QObject> made(component.create());
        QVERIFY2(made, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(made.get());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        const auto item = [&](const char *name) { return window->property(name).value<QQuickItem *>(); };
        const auto top = [&] { return item("list")->property("contentY").toDouble(); };

        Keyboard keyboard;
        keyboard.setWindow(window);
        QSignalSpy changed(&keyboard, &Keyboard::coversChanged);
        connect(&keyboard, &Keyboard::coversChanged, window, [&] { window->setProperty("covers", keyboard.covers()); });

        item("last")->forceActiveFocus();
        QTest::qWait(400);
        QCOMPARE(top(), 0.0); // nothing covers it yet
        keyboard.place({0, 300, 300, 300}, {300, 600});
        QTRY_COMPARE(top(), 500 + 80 + 24 - 300.0);
        QTest::qWait(300);

        // What the user scrolls away stays there.
        item("list")->setProperty("contentY", 100);
        QTest::qWait(400);
        QCOMPARE(top(), 100.0);

        // A long text grows under the keyboard while it is typed.
        item("last")->setProperty("text", u"line\n"_s.repeated(40));
        item("last")->setProperty("cursorPosition", 200);
        const auto bottom = [&] {
            return item("last")->mapRectToItem(item("list"), item("last")->property("cursorRectangle").toRectF()).bottom();
        };
        QTRY_VERIFY(bottom() <= 300 && bottom() > 0);

        item("first")->forceActiveFocus();
        QTRY_COMPARE(top(), 20.0);

        keyboard.place({}, {300, 600});
        QCOMPARE(keyboard.covers(), 0.0);
        QCOMPARE(changed.size(), 2);
        QCOMPARE(item("list")->height(), 600.0);
    }

    // The field or the window can go away while the keyboard is there.
    void survivesAnEnd()
    {
        Keyboard keyboard;
        auto window = std::make_unique<QQuickWindow>();
        keyboard.setWindow(window.get());
        keyboard.place({0, 300, 300, 300}, {300, 600});
        window.reset();
        QTest::qWait(300);
        QCOMPARE(keyboard.window(), nullptr);
        keyboard.place({}, {});
        QCOMPARE(keyboard.covers(), 0.0);
    }
};

QTEST_MAIN(TestKeyboard)
#include "test_keyboard.moc"
