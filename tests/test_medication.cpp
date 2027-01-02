// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Medications: skipped doses, showing each dose or all together, and what to find out.

#include "convert.h"
#include "helpers.h"
#include "store.h"
#include "medication.h"

#include <QSignalSpy>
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

QString idOf(AppModel &app, const QString &name)
{
    for (const QVariant &item : app.myData()->items()) {
        if (item.toMap()[QStringLiteral("name")] == name)
            return item.toMap()[QStringLiteral("key")].toString();
    }
    return {};
}

void start(AppModel &app, const QByteArray &text)
{
    app.createProject(QStringLiteral("Mine"));
    app.importFile(write(text));
    QVERIFY(app.finishTidy());
    app.finishChoosing();
}

// What the button in Manage data does.
void openOn(AppModel &app, const QString &name)
{
    app.editData();
    app.tidy()->setMainKey(idOf(app, name));
    QVERIFY(app.saveData());
    QVERIFY(app.closeData());
    QCOMPARE(app.measureName(), name);
}
}

class TestMedication : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void takenComesBeforeHowMuch()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        ColumnsModel *columns = app.tidy()->columns();
        const int row = rowNamed(columns, QStringLiteral("Pill"));
        const auto data = [&](int role) { return columns->index(row).data(role); };
        QCOMPARE(data(ColumnsModel::KindRole).toInt(), int(Kind::Medication));
        QCOMPARE(data(ColumnsModel::ByDoseRole).toInt(), 0);
        QCOMPARE(data(ColumnsModel::DosesRole).toMap()[QStringLiteral("count")].toInt(), 2);
        QCOMPARE(data(ColumnsModel::DosesRole).toMap()[QStringLiteral("skipped")].toInt(), 5);
        QVERIFY(app.finishTidy());
        app.finishChoosing();

        const QString key = layerKey(app, QStringLiteral("Pill"));
        QVERIFY(!key.isEmpty());
        QVariantMap pill = app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap();
        const QStringList both{QStringLiteral("Mood when taken and not taken"), QStringLiteral("Mood at each dose"),
                               QStringLiteral("Mood around a skipped dose")};
        QCOMPARE(titles(pill), both);
        const auto groups = [&](int section) {
            return pill[QStringLiteral("sections")].toList()[section].toMap()[QStringLiteral("groups")].toList();
        };
        QCOMPARE(groups(0).size(), 2);
        QCOMPARE(groups(0)[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Taken"));
        QCOMPARE(groups(1).size(), 3); // before starting, 10 mg and 20 mg

        // The chart shows it either way, and the answer has both.
        QVERIFY(!pill[QStringLiteral("byDose")].toBool());
        app.setByDose(key, true);
        pill = app.layerAnswer(key, 0)[QStringLiteral("medication")].toMap();
        QVERIFY(pill[QStringLiteral("byDose")].toBool());
        QCOMPARE(titles(pill), both);

        // It is still so when the app starts again.
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(again.layerAnswer(key, 0)[QStringLiteral("medication")].toMap()[QStringLiteral("byDose")].toBool());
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
                 QStringLiteral("Your mood was better while you took Pill than while you didn't."));
        const QString more = answer[QStringLiteral("more")].toString();
        QVERIFY(more.contains(QStringLiteral("Your mood was worse around skipped doses than on other days.")));
        QVERIFY(more.contains(QStringLiteral("not why")));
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
        QCOMPARE(row.rule.no, std::string("Pill not taken"));
        QCOMPARE(row.days.at(*Day::from(2025, 1, 31)), false); // day 30 is a skipped one
        QCOMPARE(row.days.at(*Day::from(2025, 2, 1)), true);
        QCOMPARE(row.days.at(*Day::from(2025, 1, 5)), false); // before the first dose
        QCOMPARE(row.days.count(*Day::from(2025, 2, 12)), size_t(0)); // no record
    }

    void dosesShowBelowTaken()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.setAsYesNo(true);
        const auto sides = [&] { return app.yesNo()->comparisons()[0].toMap()[QStringLiteral("sides")].toList(); };
        const auto text = [&] {
            QStringList all;
            for (const QVariant &side : sides())
                all.append(side.toMap()[QStringLiteral("name")].toString());
            return all.join(u',');
        };
        const auto number = [&](int side) { return sides()[side].toMap()[QStringLiteral("days")].toString().section(u' ', 0, 0).toInt(); };
        const QString key = layerKey(app, QStringLiteral("Pill"));
        app.setByDose(key, false);
        QCOMPARE(text(), QStringLiteral("Taken,Not taken"));
        QSignalSpy changes(app.yesNo(), &YesNoModel::changed);
        app.setByDose(key, true);
        QVERIFY(changes.size() > 0); // at once
        QCOMPARE(text(), QStringLiteral("Taken,10 mg,20 mg,Not taken"));
        QCOMPARE(number(1) + number(2), number(0));
        QVERIFY(number(1) > 0);

        // When it can't be saved, the chart stays as it was.
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            app.setByDose(key, false);
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        app.closeProblem();
        QCOMPARE(text(), QStringLiteral("Taken,10 mg,20 mg,Not taken"));
        app.setByDose(key, false);
        QCOMPARE(text(), QStringLiteral("Taken,Not taken"));
    }

    void namesOfTheSidesStay()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.setAsYesNo(true);
        YesNoModel &yesNo = *app.yesNo();
        const QString key = layerKey(app, QStringLiteral("Pill"));
        const auto no = [&] { return toQt(yesNo.rows()[1].rule.no); };
        yesNo.setEditing(key);
        QCOMPARE(yesNo.editor()[QStringLiteral("yesName")].toString(), QString());
        QCOMPARE(yesNo.editor()[QStringLiteral("suggestedNo")].toString(), QStringLiteral("Pill not taken"));
        yesNo.setYesName(QStringLiteral("Pill taken")); // as builds before this one saved it
        QCOMPARE(no(), QStringLiteral("Pill not taken"));
        QVERIFY(yesNo.rows()[1].isTaken);
        QVERIFY(!yesNo.answer()[QStringLiteral("sentence")].toString().contains(QStringLiteral("pill"))); // a name
        yesNo.setNoName(QStringLiteral("Off it"));
        QCOMPARE(no(), QStringLiteral("Off it"));
        QCOMPARE(toQt(yesNo.rows()[1].rule.yes), QStringLiteral("Pill taken"));
    }

    // 40 mornings with 10 or 20 mg, a mood 2 hours later and another one in the evening.
    void moodsInTheHoursAfterADose()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        QByteArray text = "Date,Mood,Pill\n";
        const Day first = *Day::from(2025, 1, 1);
        for (int i = 0; i < 40; ++i) {
            const QByteArray day = toQt(Day(first.number() + i)).toString(Qt::ISODate).toUtf8();
            const bool isMore = i * 7 % 5 < 2;
            text += day + " 08:00,," + (isMore ? "20 mg" : "10 mg") + '\n';
            text += day + " 10:00," + QByteArray::number((isMore ? 8 : 4) + i % 2) + ",\n";
            text += day + " 21:30," + QByteArray::number(isMore ? 1 : 9) + ",\n";
        }
        app.importFile(write(text));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QString key = layerKey(app, QStringLiteral("Pill"));
        const auto after = [&](const AppModel &in) {
            return in.layerAnswer(key, 0)[QStringLiteral("medication")].toMap()[QStringLiteral("after")].toMap();
        };
        const auto current = [&](const AppModel &in, const char *name) {
            const QVariantMap choice = after(in)[QLatin1String(name)].toMap();
            return choice[QStringLiteral("values")].toList()[choice[QStringLiteral("current")].toInt()].toInt();
        };
        QVariantList sections = after(app)[QStringLiteral("sections")].toList();
        QCOMPARE(sections.size(), 1); // no later doses
        QVariantMap morning = sections[0].toMap();
        QCOMPARE(morning[QStringLiteral("title")].toString(), QStringLiteral("Mood after a morning dose"));
        QVariantList groups = morning[QStringLiteral("groups")].toList();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("10 mg"));
        QCOMPARE(groups[0].toMap()[QStringLiteral("days")].toString(), QStringLiteral("24 moods, 2\u00a0h\u00a0after"));
        QCOMPARE(groups[1].toMap()[QStringLiteral("days")].toString(), QStringLiteral("16 moods, 2\u00a0h\u00a0after"));
        QVERIFY(groups[1].toMap()[QStringLiteral("share")].toDouble() > groups[0].toMap()[QStringLiteral("share")].toDouble());
        QCOMPARE(after(app)[QStringLiteral("leftOut")].toString(),
                 QStringLiteral("40 moods are left out: 40 with no dose in the 12 hours before."));
        const QVariantMap answer = app.layerAnswer(key, 0);
        const QString said = answer[QStringLiteral("sentence")].toString() + answer[QStringLiteral("more")].toString();
        QVERIFY(said.contains(QStringLiteral("In the hours after a morning dose, your mood was better on 20\u00a0mg than on 10\u00a0mg.")));
        QVERIFY(said.contains(QStringLiteral("not why")));

        // The user decides how many hours count, and when the morning ends.
        app.setHoursAfterDose(key, 24);
        QCOMPARE(after(app)[QStringLiteral("leftOut")].toString(), QString());
        QCOMPARE(after(app)[QStringLiteral("sections")].toList()[0].toMap()[QStringLiteral("groups")].toList()[0].toMap()[QStringLiteral("days")].toString(),
                 QStringLiteral("48 moods, 13.5\u00a0h\u00a0after"));
        app.setMorningUntil(key, 10);
        app.setHoursAfterDose(key, 0); // not possible, so nothing changes
        app.setMorningUntil(key, 24);
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(current(again, "hours"), 24);
        QCOMPARE(current(again, "morningUntil"), 10);
    }

    void tooFewMoodsAfterADoseSayNothing()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Pill\n2025-01-01 08:00,,10 mg\n2025-01-01 09:00,3,\n"
                             "2025-01-02 08:00,,20 mg\n2025-01-02 08:30,9,\n2025-01-02,5,\n"));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const auto after = [&] {
            return app.layerAnswer(layerKey(app, QStringLiteral("Pill")), 0)[QStringLiteral("medication")].toMap()[QStringLiteral("after")].toMap();
        };
        const QVariantMap section = after()[QStringLiteral("sections")].toList()[0].toMap();
        QVERIFY(section[QStringLiteral("note")].toString().startsWith(QStringLiteral("Too few moods")));
        QCOMPARE(section[QStringLiteral("groups")].toList()[1].toMap()[QStringLiteral("days")].toString(), QStringLiteral("1 mood, 30\u00a0min\u00a0after"));
        QCOMPARE(after()[QStringLiteral("leftOut")].toString(),
                 QStringLiteral("1 mood is left out: 1 about a whole day or without a time."));
    }

    void withoutTimesThereIsNoAfter()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write(days()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QVariantMap pill = app.layerAnswer(layerKey(app, QStringLiteral("Pill")), 0)[QStringLiteral("medication")].toMap();
        QVERIFY(pill[QStringLiteral("after")].toMap().isEmpty());
    }

    void aWeeklyDoseCountsForItsWeek()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        QByteArray text = "Date,Mood,Weekly\n";
        const Day first = *Day::from(2025, 1, 1);
        for (int i = 0; i < 98; ++i) {
            const bool isDose = i >= 28 && i % 7 == 0;
            text += toQt(Day(first.number() + i)).toString(Qt::ISODate).toUtf8() + ',' + QByteArray::number(i < 28 ? 3 + i % 2 : i < 63 ? 5 + i % 2 : 7 + i % 2)
                + ',' + (isDose ? i < 63 ? "2.5 mg" : "5 mg" : "") + '\n';
        }
        app.importFile(write(text));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QVariantMap medication = app.layerAnswer(layerKey(app, QStringLiteral("Weekly")), 0)[QStringLiteral("medication")].toMap();
        const QVariantList taken = medication[QStringLiteral("sections")].toList()[0].toMap()[QStringLiteral("groups")].toList();
        QCOMPARE(taken[0].toMap()[QStringLiteral("days")].toString(), QStringLiteral("70 days"));
        QCOMPARE(taken[1].toMap()[QStringLiteral("days")].toString(), QStringLiteral("28 days"));
        app.setAsYesNo(true);
        const auto &row = app.yesNo()->rows()[1];
        QCOMPARE(row.days.size(), size_t(105)); // the last dose, on day 91, counts for two weeks
        QCOMPARE(row.days.at(Day(first.number() + 31)), true); // between two doses
    }

    // One skipped dose is still taken, two in a row are not, and the screens say so.
    void aWeeklyDoseLastsThroughOneMissed()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        QByteArray text = "Date,Mood,Weekly\n";
        const Day first = *Day::from(2025, 1, 1);
        for (int i = 0; i < 98; ++i) {
            const bool isSkipped = i == 21 || i == 49 || i == 56;
            text += toQt(Day(first.number() + i)).toString(Qt::ISODate).toUtf8() + ',' + QByteArray::number(3 + i % 3) + ','
                + (i % 7 ? "" : isSkipped ? "skipped" : "5 mg") + '\n';
        }
        app.importFile(write(text));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QVariantMap answer = app.layerAnswer(layerKey(app, QStringLiteral("Weekly")), 0);
        const QVariantMap medication = answer[QStringLiteral("medication")].toMap();
        QCOMPARE(medication[QStringLiteral("skipped")].toInt(), 3);
        const QVariantList taken = medication[QStringLiteral("sections")].toList()[0].toMap()[QStringLiteral("groups")].toList();
        QCOMPARE(taken[0].toMap()[QStringLiteral("days")].toString(), QStringLiteral("91 days"));
        QCOMPARE(taken[1].toMap()[QStringLiteral("days")].toString(), QStringLiteral("7 days"));
        QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("from the second missed dose in a row")));
        app.setAsYesNo(true);
        const auto &row = app.yesNo()->rows()[1];
        QCOMPARE(row.days.at(Day(first.number() + 21)), true);
        QCOMPARE(row.days.at(Day(first.number() + 55)), true);
        QCOMPARE(row.days.at(Day(first.number() + 56)), false);
    }

    void theChartOpensOnAMedication()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app, days());
        QCOMPARE(app.measureName(), QStringLiteral("Mood")); // never a medication by itself
        const size_t layers = app.shownLayers().size();
        openOn(app, QStringLiteral("Pill"));
        QVERIFY(!layerKey(app, QStringLiteral("Mood")).isEmpty()); // it is still on the chart
        QCOMPARE(app.shownLayers().size(), layers);

        const auto on = [&](int month, int day) -> std::optional<double> {
            const DailyValues values = app.measureDays();
            const auto it = values.find(*Day::from(2025, month, day));
            return it == values.end() ? std::nullopt : std::optional(it->second);
        };
        QCOMPARE(on(1, 5), 0.0); // before the first dose
        QCOMPARE(on(1, 31), 0.0); // skipped
        QCOMPARE(on(2, 1), 1.0);
        QVERIFY(!on(2, 12)); // no record, and so nobody knows
        // Both views say the same about every day.
        app.setAsYesNo(true);
        const auto &row = app.yesNo()->rows()[0];
        QCOMPARE(row.rule.yes, std::string("Pill taken"));
        QCOMPARE(row.days.size(), app.measureDays().size());
        for (const auto &[day, taken] : app.measureDays())
            QCOMPARE(row.days.at(day), taken == 1);
        app.setAsYesNo(false);

        const QVariantMap answer = app.layerAnswer(layerKey(app, QStringLiteral("Mood")), 0);
        QVERIFY(!answer[QStringLiteral("groups")].toList().isEmpty());
        QVERIFY(answer[QStringLiteral("groups")].toList()[0].toMap()[QStringLiteral("value")].toString().endsWith(QStringLiteral("% Taken")));
        QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("with a skipped dose")));

        // The user says what the days without a record were.
        app.editData();
        app.tidy()->columns()->setUnmarked(rowNamed(app.tidy()->columns(), QStringLiteral("Pill")), int(Unmarked::Skipped));
        QVERIFY(app.saveData() && app.closeData());
        QCOMPARE(on(2, 12), 0.0);

        openOn(app, QStringLiteral("Mood")); // and back
        QVERIFY(!layerKey(app, QStringLiteral("Pill")).isEmpty());
        QCOMPARE(app.shownLayers().size(), layers);
    }

    void theChartShowsHowMuchWasTaken()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app, days());
        app.setByDose(layerKey(app, QStringLiteral("Pill")), true);
        openOn(app, QStringLiteral("Pill"));
        QCOMPARE(app.measureReading().kind, Kind::Number);
        QCOMPARE(app.measureReading().unit, std::string("mg"));
        const DailyValues values = app.measureDays();
        QCOMPARE(values.at(*Day::from(2025, 1, 5)), 0.0);
        QCOMPARE(values.at(*Day::from(2025, 1, 31)), 0.0);
        QCOMPARE(values.at(*Day::from(2025, 2, 1)), 10.0);
        QCOMPARE(values.at(*Day::from(2025, 4, 2)), 20.0);
        QVERIFY(!app.layerAnswer(layerKey(app, QStringLiteral("Mood")), 0).isEmpty());
    }

    void withoutTheAmountItIsTakenOrNot()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        QByteArray text = "Date,Mood,Pill\n";
        for (int i = 1; i <= 28; ++i)
            text += "2025-01-" + QByteArray::number(i).rightJustified(2, '0') + ",5," + (i < 9 ? "10 mg" : i < 19 ? "2 mL" : "taken") + '\n';
        start(app, text);
        app.setByDose(layerKey(app, QStringLiteral("Pill")), true);
        openOn(app, QStringLiteral("Pill"));
        QCOMPARE(app.measureReading().kind, Kind::YesNo);
        QCOMPARE(app.measureDays().size(), size_t(28));
    }

    void theChartStaysOnItAfterAnotherImport()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            start(app, days());
            openOn(app, QStringLiteral("Pill"));
            app.importFile(write("Date,Walk\n2025-01-01,3\n2025-01-02,4\n", QStringLiteral("walk.csv")));
            QVERIFY(app.finishTidy());
            app.finishChoosing();
            QCOMPARE(app.measureName(), QStringLiteral("Pill"));
        }
        AppModel again(folder.path()); // and after the app was closed
        again.openProject(again.list()->index(0).data(ProjectList::IdRole).toString());
        QCOMPARE(again.measureName(), QStringLiteral("Pill"));
        // Without it, the chart goes back to what it would open on by itself.
        again.takeOut(idOf(again, QStringLiteral("Pill")));
        QCOMPARE(again.measureName(), QStringLiteral("Mood"));
    }

    void nothingChangesIfItCantBeSaved()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app, days());
        const auto layers = app.shownLayers();
        app.editData();
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            app.tidy()->setMainKey(idOf(app, QStringLiteral("Pill")));
            app.saveData();
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        QCOMPARE(app.shownLayers(), layers);
    }

    void theChartOpensOnWordsAndDates()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        QByteArray text = "Date,Mood,Place\n";
        for (int i = 1; i <= 28; ++i)
            text += "2025-01-" + QByteArray::number(i).rightJustified(2, '0') + ',' + QByteArray::number(1 + i % 5) + ',' + (i % 3 ? "home" : "work") + '\n';
        start(app, text);
        openOn(app, QStringLiteral("Place"));
        QCOMPARE(app.measureReading().yes.yes, std::string("home"));
        QCOMPARE(app.measureDays().at(*Day::from(2025, 1, 1)), 1.0);
        QCOMPARE(app.measureDays().at(*Day::from(2025, 1, 3)), 0.0);
        app.showLog();
        QVERIFY(app.log()->logSpan({}, QStringLiteral("Trip"), QStringLiteral("2025-01-05"), QStringLiteral("2025-01-07")));
        app.showChart();
        openOn(app, QStringLiteral("Trip"));
        QCOMPARE(app.measureDays().size(), size_t(28));
        QCOMPARE(app.measureDays().at(*Day::from(2025, 1, 6)), 1.0);
        QCOMPARE(app.measureDays().at(*Day::from(2025, 1, 8)), 0.0);
        const QVariantMap answer = app.layerAnswer(layerKey(app, QStringLiteral("Mood")), 0);
        QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("Every day of Trip counts as a yes")));
    }
};

QTEST_GUILESS_MAIN(TestMedication)
#include "test_medication.moc"
