// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Moods in the user's own groups.

#include "helpers.h"

#include <QTest>

using namespace basset;

class TestGroups : public QObject
{
    Q_OBJECT

    static QVariantMap group(const GroupsModel &groups, int place) { return groups.groupList()[place].toMap(); }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }

    void groupsAreMadeAndKept()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            app.openSample();
            const auto records = app.mainMeasure()->records.size();
            GroupsModel &groups = *app.groups();
            QVERIFY(groups.fits());
            QVERIFY(!groups.made());
            app.setAsGroups(true); // there are none yet
            QVERIFY(!app.asGroups());

            groups.start();
            QCOMPARE(groups.groupList().size(), 3);
            groups.join(1);
            groups.split(0, 2);
            QCOMPARE(groups.groupList().size(), 3);
            QCOMPARE(group(groups, 1)[QStringLiteral("name")].toString(), QStringLiteral("Slightly Pleasant"));
            groups.rename(1, QStringLiteral("  "));
            QVERIFY(!groups.save());
            QCOMPARE(groups.wrong(), 1);
            groups.rename(1, QStringLiteral("good days"));
            QVERIFY(!groups.save());
            QVERIFY(groups.error().contains(QStringLiteral("different name")));
            QVERIFY(!groups.made()); // nothing is saved so far
            groups.rename(1, QStringLiteral("Fine days"));
            QVERIFY(groups.save());
            QVERIFY(app.asGroups());
            QVERIFY(!app.asYesNo());
            QCOMPARE(app.mainMeasure()->records.size(), records);
        }
        AppModel app(folder.path());
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(app.asGroups());
        app.setAsYesNo(true);
        QVERIFY(!app.asGroups());
        app.setAsGroups(true);
        QCOMPARE(app.mainMeasure()->reading.groups[1].name, std::string("Fine days"));
        app.groups()->start();
        app.groups()->startOver(); // only on the screen
        QCOMPARE(app.mainMeasure()->reading.groups[1].name, std::string("Fine days"));
    }

    // The groups change what the bars show, and never whether there is a link.
    void theAnswerStaysTheSame()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        app.addLayer(QStringLiteral("daylight"));
        const QVariantMap before = app.layerAnswer(QStringLiteral("daylight"), 0);
        app.groups()->start();
        QVERIFY(app.groups()->save());
        const QVariantMap after = app.layerAnswer(QStringLiteral("daylight"), 0);
        for (const char *same : {"verdict", "sentence", "more"})
            QCOMPARE(after[QLatin1String(same)], before[QLatin1String(same)]);
        QVERIFY(after[QStringLiteral("groups")].toList()[0].toMap()[QStringLiteral("value")].toString().endsWith(u'%'));
        QVERIFY(after[QStringLiteral("groupsNote")].toString().contains(QStringLiteral("Good days")));
    }

    // Apple Health's moods start as a yes or no, and can be grouped all the same.
    void aYesOrNoAboutMoodCanBeGrouped()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        QVERIFY(app.log()->create(QStringLiteral("Mood"), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
        QVERIFY(!app.groups()->fits()); // no levels yet
        app.createProject(QStringLiteral("Other"));
        app.importFile(write("Date,Mood\n2025-01-01,0.5\n2025-01-02,0\n2025-01-03,-0.7\n"));
        const int row = rowNamed(app.tidy()->columns(), QStringLiteral("Mood"));
        app.tidy()->columns()->setKind(row, int(Kind::Mood));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        QVERIFY(app.groups()->fits());
    }
};

QTEST_GUILESS_MAIN(TestGroups)
#include "test_groups.moc"
