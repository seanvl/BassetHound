// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// What the app remembers about drawing charts, apart from any project.

#include "helpers.h"

#include <QDir>
#include <QSignalSpy>
#include <QTest>

class TestChartSettings : public QObject
{
    Q_OBJECT

    static QString fileIn(const QTemporaryDir &folder) { return folder.filePath(QStringLiteral("chart-settings.ini")); }

private slots:
    void staysAfterARestart()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            QVERIFY(!app.chartSettings()->isCompact()); // the full scale, unless the user wants it otherwise
            app.openSample();
            QSignalSpy saved(&app, &AppModel::projectChanged);
            app.chartSettings()->setCompact(true);
            QCOMPARE(saved.size(), 0); // no project is saved for it
            QVERIFY(app.problem().isEmpty());
        }
        {
            AppModel app(folder.path());
            QVERIFY(app.chartSettings()->isCompact());
            app.chartSettings()->setCompact(false);
        }
        AppModel app(folder.path());
        QVERIFY(!app.chartSettings()->isCompact());
    }

    void aDamagedFileMeansFullScale()
    {
        QTemporaryDir folder;
        QFile file(fileIn(folder));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray("\x00\xff[chart\ncompact=maybe", 20));
        file.close();
        AppModel app(folder.path());
        QVERIFY(!app.chartSettings()->isCompact());
        QVERIFY(app.notice().isEmpty()); // nothing the user has to do
    }

    // The chart still changes, and the app says that it won't last.
    void saysWhenItCannotBeSaved()
    {
        QTemporaryDir folder;
        QVERIFY(QDir().mkpath(fileIn(folder))); // a folder is in the way
        AppModel app(folder.path());
        app.openSample();
        const auto records = app.mainMeasure()->records.size();
        app.chartSettings()->setCompact(true);
        QVERIFY(app.chartSettings()->isCompact());
        QVERIFY(app.problem()[QStringLiteral("text")].toString().contains(QStringLiteral("could not remember")));
        app.closeProblem();
        QCOMPARE(app.mainMeasure()->records.size(), records);
    }
};

QTEST_GUILESS_MAIN(TestChartSettings)
#include "test_chartsettings.moc"
