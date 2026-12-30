// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "dailyseries.h"

#include <QTest>

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void levels_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("name");
        QTest::newRow("lowest") << -1.0 << "Very Unpleasant";
        QTest::newRow("low") << -0.3 << "Slightly Unpleasant";
        QTest::newRow("middle") << 0.0 << "Neutral";
        QTest::newRow("high") << 0.6 << "Pleasant";
        QTest::newRow("highest") << 1.0 << "Very Pleasant";
    }
    void levels()
    {
        QFETCH(double, value);
        QFETCH(QString, name);
        QCOMPARE(moodLevelName(moodLevel(value)), name);
    }

    void averageSkipsMissingDays()
    {
        const DailySeries series{QDate(2026, 1, 1), {0.2, std::nullopt, 0.6}};
        QCOMPARE(*series.average(), 0.4);
        QVERIFY(!DailySeries{}.average());
    }

    void movingAverage()
    {
        const DailySeries series{QDate(2026, 1, 1), {0.0, 0.3, std::nullopt, 0.9}};
        const auto trend = series.movingAverage(1);
        QCOMPARE(*trend[0], 0.15);
        QCOMPARE(*trend[1], 0.15);
        QVERIFY(!trend[2]);
        QCOMPARE(*trend[3], 0.9);
    }

    void usualGap()
    {
        const DailySeries daily{QDate(2026, 1, 1), {1.0, std::nullopt, 2.0, 3.0, 4.0}};
        QCOMPARE(daily.usualGap(), 1);
        const DailySeries weekly{QDate(2026, 1, 1), {1.0, {}, {}, {}, {}, {}, {}, 2.0}};
        QCOMPARE(weekly.usualGap(), 7);
        QCOMPARE(DailySeries{}.usualGap(), 1);
    }
};

QTEST_APPLESS_MAIN(TestCore)
#include "test_core.moc"
