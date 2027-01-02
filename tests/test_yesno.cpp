// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// The chart as yes or no.

#include "helpers.h"

#include <QTest>

#include <cmath>

using namespace basset;

static QVariant of(const QVariantMap &map, const char *name)
{
    return map[QLatin1String(name)];
}

class TestYesNo : public QObject
{
    Q_OBJECT

    // Sixty days. Mood follows sleep except on every tenth day, and coffee goes with
    // nothing.
    static QByteArray madeUp()
    {
        QByteArray text = "Date,Mood,Sleep,Coffee,Place\n";
        for (int i = 0; i < 60; ++i) {
            const bool slept = i % 2 == 0;
            const bool good = slept != (i % 10 == 0);
            text += QDate(2025, 1, 1).addDays(i).toString(Qt::ISODate).toUtf8() + (good ? ",6," : ",2,")
                + (slept ? "8.5" : "6") + (i % 4 < 2 ? ",yes," : ",no,") + (i % 3 ? "Home" : "Out") + "\n";
        }
        return text;
    }
    static void open(AppModel &app)
    {
        app.createProject(QStringLiteral("Me"));
        app.importFile(write(madeUp()));
        QVERIFY(app.finishTidy());
        app.finishChoosing(); // three new layers come ticked
        app.setAsYesNo(true);
    }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }

    void findsMixesAndExceptions()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        open(app);
        YesNoModel &view = *app.yesNo();
        QCOMPARE(view.rowList().size(), 4);
        QCOMPARE(of(view.rowList()[0].toMap(), "yes").toString(), QStringLiteral("Good days"));
        QCOMPARE(of(view.rowList()[0].toMap(), "no").toString(), QStringLiteral("Rough days"));
        app.removeLayer(QStringLiteral("data:") + QString::fromStdString(std::get<std::string>(view.rows()[3].item)));
        const QVariantMap answer = view.answer();
        QCOMPARE(of(answer, "sentence").toString(), QStringLiteral("Good days went with sleep 8.5 or more."));
        QVERIFY(of(answer, "more").toString().startsWith(QStringLiteral("That was so on 80% of those 30 days, and on 0% of the other 30.")));
        QVERIFY(of(answer, "rest").toString().contains(QStringLiteral("No clear link: coffee.")));
        QCOMPARE(view.mixes().mixes.size(), size_t(4));
        QCOMPARE(view.againstList().size(), 6);
        const QVariantMap group = view.mixList()[0].toMap();
        QVERIFY(of(group, "name").toString().startsWith(QStringLiteral("More sleep, ")));
        QCOMPARE(of(group, "percent").toString(), QStringLiteral("80% good"));
        QCOMPARE(of(group, "days").toString(), QStringLiteral("only 15 days"));
        QCOMPARE(of(group, "text").toString(), QStringLiteral("80% of 15 days were good, few days"));
        QCOMPARE(YesNoModel::daysText(197), QStringLiteral("197 days"));
        view.pickDay(view.againstList()[0].toMap()[QStringLiteral("day")].toInt());
        QVERIFY(view.pickedText().contains(QStringLiteral("went against")));
        QVERIFY(view.pickedText().contains(QStringLiteral("Sleep: 8.5")));
        view.setDays(7);
        QCOMPARE(of(view.answer(), "verdict").toString(), QStringLiteral("Not enough data"));
    }

    void theLineCanBeMoved()
    {
        QTemporaryDir folder;
        QString id;
        QString place;
        {
            AppModel app(folder.path());
            open(app);
            YesNoModel &view = *app.yesNo();
            for (const QVariant &row : view.rowList()) {
                const QString key = of(row.toMap(), "key").toString();
                view.setEditing(key);
                QVERIFY(!of(view.editor(), "count").toString().isEmpty());
                if (of(view.editor(), "name") == QStringLiteral("Place"))
                    place = key;
                if (of(view.editor(), "name") != QStringLiteral("Sleep"))
                    continue;
                id = key;
                QCOMPARE(of(view.editor(), "from").toDouble(), 8.5);
                QVERIFY(!of(view.editor(), "isChanged").toBool());
                view.tryFrom(6); // while it moves, nothing is saved
                QCOMPARE(of(view.editor(), "count").toString(), QStringLiteral("In these dates: more sleep on 60 days, less sleep on 0."));
                QVERIFY(!of(view.editor(), "isChanged").toBool());
                view.saveFrom(6.5);
                view.setBelow(true);
                QCOMPARE(of(view.editor(), "rule").toString(), QStringLiteral("6.5 or less"));
                QCOMPARE(of(view.editor(), "suggestedYes").toString(), QStringLiteral("Less sleep")); // turned around
                view.setYesName(QStringLiteral("Slept badly"));
            }
            view.setEditing(place);
            QCOMPARE(of(view.editor(), "rule").toString(), QStringLiteral("Home")); // the usual one
            view.toggleWord(QStringLiteral("Home")); // the only one stays
            view.toggleWord(QStringLiteral("Out"));
            QCOMPARE(of(view.editor(), "rule").toString(), QStringLiteral("Home or Out"));
        }
        AppModel app(folder.path());
        app.openProject(of(app.projects()[0].toMap(), "id").toString());
        QVERIFY(app.asYesNo());
        YesNoModel &view = *app.yesNo();
        QCOMPARE(of(view.answer(), "sentence").toString(), QStringLiteral("Good days went with not slept badly."));
        view.setEditing(id);
        QCOMPARE(of(view.editor(), "yesName").toString(), QStringLiteral("Slept badly"));
        view.useSuggested();
        QCOMPARE(of(view.editor(), "from").toDouble(), 8.5);
        QCOMPARE(of(view.editor(), "yesName").toString(), QStringLiteral("Slept badly"));
    }

    // Both sides can have a name of their own, and an empty one brings back the suggestion.
    void bothSidesHaveNames()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            open(app);
            YesNoModel &view = *app.yesNo();
            view.setEditing(of(view.rowList()[0].toMap(), "key").toString());
            view.setNoName(QStringLiteral("Low mood"));
            QCOMPARE(view.sideName(0, true), QStringLiteral("Good days"));
            view.setYesName(QStringLiteral("Fine"));
            QCOMPARE(view.sideName(0, false), QStringLiteral("Low mood")); // still there
        }
        AppModel app(folder.path());
        app.openProject(of(app.projects()[0].toMap(), "id").toString());
        YesNoModel &view = *app.yesNo();
        QCOMPARE(view.sideName(0, true), QStringLiteral("Fine"));
        QCOMPARE(view.sideName(0, false), QStringLiteral("Low mood"));
        view.setEditing(of(view.rowList()[0].toMap(), "key").toString());
        view.setYesName({});
        view.setNoName({});
        QCOMPARE(view.sideName(0, false), QStringLiteral("Rough days"));
    }

    // Changing something else keeps the rules, and a rule never changes the other view.
    void daylightHasARuleToo()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        app.addLayer(QStringLiteral("daylight"));
        QVERIFY(!app.asYesNo()); // a scale opens as it always did
        const QVariantMap before = app.layerAnswer(QStringLiteral("daylight"), 0);
        app.setAsYesNo(true);
        YesNoModel &view = *app.yesNo();
        view.setDays(0);
        view.setEditing(QStringLiteral("daylight"));
        view.saveFrom(15);
        QCOMPARE(of(view.editor(), "rule").toString(), QStringLiteral("15 h or more"));
        QCOMPARE(app.layerAnswer(QStringLiteral("daylight"), 0), before);
        const auto &row = view.rows()[1];
        for (const auto &[day, yes] : row.days)
            QCOMPARE(yes, row.layer.values.at(day) >= 15);
        view.setLimit(0);
        QVERIFY(view.missing().contains(QStringLiteral("Daylight"))); // says what it leaves out
        QVERIFY(!view.note().isEmpty());
    }

    // One thing at a time, whatever the other rows say.
    void comparesEachRowAlone()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Me"));
        QVERIFY(app.yesNo()->comparisons().isEmpty()); // nothing to compare yet
        QVERIFY(app.yesNo()->pickedDays().isEmpty());
        app.importFile(write(madeUp()));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.setAsYesNo(true);
        YesNoModel &view = *app.yesNo();
        QCOMPARE(view.comparisonsTitle(), QStringLiteral("Good days, one thing at a time"));
        QCOMPARE(view.comparisons().size(), 3);
        const auto named = [&](const QString &name) {
            for (const QVariant &one : view.comparisons()) {
                if (of(one.toMap(), "name") == name)
                    return one.toMap();
            }
            return QVariantMap();
        };
        const QVariantMap sleep = named(QStringLiteral("Sleep"));
        QCOMPARE(of(sleep, "note").toString(), QStringLiteral("Strong link"));
        const QVariantList sides = of(sleep, "sides").toList();
        QCOMPARE(of(sides[0].toMap(), "name").toString(), QStringLiteral("More sleep"));
        QCOMPARE(of(sides[0].toMap(), "percent").toString(), QStringLiteral("80%"));
        QCOMPARE(of(sides[0].toMap(), "days").toString(), QStringLiteral("30 days"));
        QCOMPARE(of(sides[1].toMap(), "percent").toString(), QStringLiteral("0%"));
        const QVariantMap coffee = named(QStringLiteral("Coffee"));
        QCOMPARE(of(coffee, "note").toString(), QStringLiteral("No clear link"));
        QCOMPARE(of(of(coffee, "sides").toList()[1].toMap(), "name").toString(), QStringLiteral("No"));

        // A range with too little in it says so, and a side without days has no share.
        view.setDays(1);
        const QVariantList few = of(named(QStringLiteral("Sleep")), "sides").toList();
        QCOMPARE(of(named(QStringLiteral("Sleep")), "note").toString(), QStringLiteral("Not enough data"));
        QCOMPARE(of(few[0].toMap(), "hasDays").toBool(), !of(few[1].toMap(), "hasDays").toBool());
        const QVariantMap empty = (of(few[0].toMap(), "hasDays").toBool() ? few[1] : few[0]).toMap();
        QCOMPARE(of(empty, "days").toString(), QStringLiteral("No days"));
        QVERIFY(of(empty, "percent").toString().isEmpty());
    }

    void aGroupShowsItsDays()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        open(app);
        YesNoModel &view = *app.yesNo();
        QVERIFY(view.pickedDays().isEmpty());
        view.pickMix(0);
        const QVariantList days = view.pickedDays();
        QCOMPARE(days.size(), int(view.mixes().mixes[0].days()));
        for (int i = 1; i < days.size(); ++i) // the newest first
            QVERIFY(of(days[i - 1].toMap(), "day").toInt() > of(days[i].toMap(), "day").toInt());
        QCOMPARE(of(view.mixList()[0].toMap(), "sides").toList().size(), 3);
        QVERIFY(view.pickedDaysNote().isEmpty());
        view.pickMix(99); // there is none
        QVERIFY(view.pickedDays().isEmpty());
    }

    void yesNoCanBeTheMainMeasure()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Me"));
        QByteArray text = "Date,Walk,Coffee\n";
        for (int i = 0; i < 40; ++i)
            text += QDate(2025, 1, 1).addDays(i).toString(Qt::ISODate).toUtf8() + (i % 4 ? ",yes," : ",no,") + (i % 2 ? "yes\n" : "no\n");
        app.importFile(write(text));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        QCOMPARE(app.measureName(), QStringLiteral("Walk"));
        // How often one was yes on days with and without the other.
        const QVariantList groups = app.layerAnswer(app.layers()[0].toMap()[QStringLiteral("key")].toString(), 0)[QStringLiteral("groups")].toList();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(of(groups[0].toMap(), "value").toString(), QStringLiteral("100% Yes"));
        QCOMPARE(of(groups[1].toMap(), "value").toString(), QStringLiteral("50% Yes"));
    }
};

QTEST_GUILESS_MAIN(TestYesNo)
#include "test_yesno.moc"
