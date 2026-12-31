// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Medications: skipped doses, showing each dose or all together, and what to find out.

#include "convert.h"
#include "helpers.h"
#include "medication.h"

#include <QTest>

using namespace basset;

namespace {
QString layerKey(const AppModel &app, const QString &name)
{
    for (const QVariant &layer : app.layers()) {
        if (layer.toMap()[QStringLiteral("name")] == name)
            return layer.toMap()[QStringLiteral("key")].toString();
    }
    return {};
}

QStringList titles(const QVariantMap &medication)
{
    QStringList all;
    for (const QVariant &section : medication[QStringLiteral("sections")].toList())
        all.append(section.toMap()[QStringLiteral("title")].toString());
    return all;
}

QStringList goalTexts(const AppModel &app)
{
    QStringList all;
    for (const QVariant &goal : const_cast<AppModel &>(app).tidy()->goals())
        all.append(goal.toMap()[QStringLiteral("text")].toString());
    return all;
}

QString goalKey(AppModel &app, const QString &text)
{
    for (const QVariant &goal : app.tidy()->goals()) {
        if (goal.toMap()[QStringLiteral("text")] == text)
            return goal.toMap()[QStringLiteral("key")].toString();
    }
    return {};
}

// 100 days: none for 20, then 10 mg for 40 and 20 mg for 40. Every 15th dose is skipped, and
// every 14th day has no record.
QByteArray days(bool withOthers = false)
{
    QByteArray text = withOthers ? "Date,Mood,Pill,Steps\n" : "Date,Mood,Pill\n";
    const Day first = *Day::from(2025, 1, 1);
    for (int i = 0; i < 100; ++i) {
        const Day day(first.number() + i);
        const bool skipped = i >= 20 && i % 15 == 0;
        const int strength = i < 20 ? 0 : i < 60 ? 10 : 20;
        text += toQt(day).toString(Qt::ISODate).toUtf8() + ',';
        text += QByteArray::number(skipped ? 2 : 4 + strength / 10 + i % 2) + ',';
        text += skipped ? QByteArray("skipped") : strength == 0 || i % 14 == 0 ? QByteArray() : QByteArray::number(strength) + " mg";
        if (withOthers)
            text += ',' + QByteArray::number(5000 + i * 37 % 900);
        text += '\n';
    }
    return text;
}
}

class TestMedication : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void neitherWayIsAssumed()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        ColumnsModel *columns = app.tidy()->columns();
        const int row = rowNamed(columns, QStringLiteral("Pill"));
        const auto data = [&](int role) { return columns->index(row).data(role); };
        QCOMPARE(data(ColumnsModel::KindRole).toInt(), int(Kind::Medication));
        QCOMPARE(data(ColumnsModel::ByDoseRole).toInt(), -1);
        QCOMPARE(data(ColumnsModel::DosesRole).toMap()[QStringLiteral("count")].toInt(), 2);
        QCOMPARE(data(ColumnsModel::DosesRole).toMap()[QStringLiteral("skipped")].toInt(), 5);
        QVERIFY(app.finishTidy());
        app.finishChoosing();

        const QString key = layerKey(app, QStringLiteral("Pill"));
        QVERIFY(!key.isEmpty());
        QVariantMap pill = app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap();
        QVERIFY(pill[QStringLiteral("choose")].toBool());
        QCOMPARE(titles(pill), QStringList{QStringLiteral("Mood around a skipped dose")});

        // Each way, and back. The records stay as they were in the file.
        app.setByDose(key, true);
        pill = app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap();
        QVERIFY(!pill[QStringLiteral("choose")].toBool());
        QCOMPARE(titles(pill)[0], QStringLiteral("Mood at each dose"));
        QCOMPARE(pill[QStringLiteral("sections")].toList()[0].toMap()[QStringLiteral("groups")].toList().size(), 3);
        app.setByDose(key, false);
        pill = app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap();
        QCOMPARE(titles(pill)[0], QStringLiteral("Mood with and without it"));
        QCOMPARE(pill[QStringLiteral("sections")].toList()[0].toMap()[QStringLiteral("groups")].toList().size(), 2);

        // It is still so when the app starts again.
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(!again.layerAnswer(key, 0)[QStringLiteral("medication")].toMap()[QStringLiteral("choose")].toBool());
    }

    void noRecordIsNotSkipped()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QString key = layerKey(app, QStringLiteral("Pill"));
        const auto count = [&](const char *name) {
            return app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap()[QLatin1String(name)].toInt();
        };
        const int unmarked = count("unmarked");
        const int taken = count("taken");
        QVERIFY(unmarked > 0);
        QCOMPARE(count("skipped"), 5);
        // Only when the user says so.
        app.setUnmarked(key, int(Unmarked::Skipped));
        QCOMPARE(count("skipped"), 5 + unmarked);
        QCOMPARE(count("unmarked"), 0);
        app.setUnmarked(key, int(Unmarked::Taken));
        QCOMPARE(count("taken"), taken + unmarked);
        app.setUnmarked(key, int(Unmarked::Unknown));
        QCOMPARE(count("unmarked"), unmarked);

        // The answer says what happened, and does not say why.
        const QVariantMap answer = app.layerAnswer(key, 0);
        QCOMPARE(answer[QStringLiteral("sentence")].toString(),
                 QStringLiteral("Your mood was worse around skipped doses than on other days."));
        QVERIFY(answer[QStringLiteral("more")].toString().contains(QStringLiteral("not why")));
    }

    void theGoalDecidesWhatShows()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days(true)));
        const QStringList expected{QStringLiteral("What goes with my mood"), QStringLiteral("What goes with Steps"),
                                   QStringLiteral("Whether my medication helps"),
                                   QStringLiteral("What happens when I skip a dose"), QStringLiteral("I'm just looking")};
        QCOMPARE(goalTexts(app), expected);
        QVERIFY(app.tidy()->goal().isEmpty()); // nothing is chosen for the user

        app.tidy()->setGoal(goalKey(app, expected[1]));
        QVERIFY(app.tidy()->goalText().contains(QStringLiteral("Steps")));
        app.tidy()->setGoal(goalKey(app, expected[0]));
        app.tidy()->setGoal(goalKey(app, expected[3]));
        QVERIFY(app.tidy()->goalText().contains(QStringLiteral("Pill")));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        QCOMPARE(app.layers()[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Pill"));
    }

    void oneChoiceIsNoQuestion()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood\n2025-01-01,3\n2025-01-02,8\n"));
        QVERIFY(app.tidy()->goals().isEmpty());
    }

    void aDoseIsLogged()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.showLog();
        QVariantMap pill;
        for (const QVariant &thing : app.log()->things()) {
            if (thing.toMap()[QStringLiteral("name")] == QStringLiteral("Pill"))
                pill = thing.toMap();
        }
        const QString key = pill[QStringLiteral("key")].toString();
        QVERIFY(pill[QStringLiteral("options")].toStringList().contains(QStringLiteral("skipped")));
        QVERIFY(app.log()->log(key, QStringLiteral("skipped")));
        QVERIFY(!app.log()->log(key, QStringLiteral("blue")));
    }

    void asYesOrNoASkipIsANo()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.setAsYesNo(true);
        const auto &row = app.yesNo()->rows()[1];
        QCOMPARE(row.rule.yes, std::string("Pill taken"));
        QCOMPARE(row.rule.no, std::string("Pill skipped"));
        QCOMPARE(row.days.at(*Day::from(2025, 1, 31)), false); // day 30 is a skipped one
        QCOMPARE(row.days.at(*Day::from(2025, 2, 1)), true);
    }
};

QTEST_GUILESS_MAIN(TestMedication)
#include "test_medication.moc"
