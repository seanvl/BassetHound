// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Data from memory: that it is never counted unless the user asks for that, and that what
// was saved is never lost.

#include "convert.h"
#include "helpers.h"

#include <QTest>

using namespace basset;

class TestMemory : public QObject
{
    Q_OBJECT

    static QString idOf(const AppModel &app, const QString &project)
    {
        for (const QVariant &one : app.projects()) {
            if (one.toMap()[QStringLiteral("name")] == project)
                return one.toMap()[QStringLiteral("id")].toString();
        }
        return {};
    }
    static QVariantMap held(AppModel &app, const QString &name)
    {
        for (const QVariant &one : app.myData()->items()) {
            if (one.toMap()[QStringLiteral("name")] == name)
                return one.toMap();
        }
        return {};
    }
    static QString keyOf(AppModel &app, const QString &name) { return held(app, name)[QStringLiteral("key")].toString(); }
    static QVariantMap item(AppModel &app, int place = 0)
    {
        return app.memory()->items().value(place).toMap();
    }
    static QString text(AppModel &app, const char *name, int place = 0)
    {
        return item(app, place)[QLatin1String(name)].toString();
    }
    static void onDay(AppModel &app, int month, int day)
    {
        app.memory()->setClock([=] { return QDate(2026, month, day); });
    }
    // Writes one down, as the form does.
    static bool enter(AppModel &app, const QString &words, const QString &first, const QString &last,
                      const QString &about = {}, bool onlyHere = false)
    {
        MemoryModel *memory = app.memory();
        memory->add(QStringLiteral("chart"));
        memory->enter(QStringLiteral("text"), words);
        memory->enter(QStringLiteral("first"), first);
        memory->enter(QStringLiteral("stillGoing"), last.isEmpty());
        if (!last.isEmpty())
            memory->enter(QStringLiteral("last"), last);
        memory->enter(QStringLiteral("about"), about.isEmpty() ? QString() : keyOf(app, about));
        memory->enter(QStringLiteral("onlyHere"), onlyHere);
        return memory->save();
    }
    // 60 days of mood, which is better in February, and sleep on a few days.
    static void makeProject(AppModel &app)
    {
        QByteArray file = "Date,Mood,Sleep\n";
        for (int day = 0; day < 59; ++day) {
            const QDate date = QDate(2026, 1, 1).addDays(day);
            file += date.toString(Qt::ISODate).toLatin1() + ',' + QByteArray::number(day < 31 ? 3 + day % 3 : 6 + day % 3) + ','
                + (day >= 40 && day < 44 ? "7" : "") + '\n';
        }
        QCOMPARE(app.createProject(QStringLiteral("First")), QString());
        app.importFile(write(file));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        onDay(app, 3, 1);
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
    }
    // How many changes My data keeps, so that nothing it said is lost.
    static size_t earlierCount(const QTemporaryDir &folder, const QString &key)
    {
        Store::Problem problem;
        const auto store = Store::open(folder.filePath(QStringLiteral("my-data/my-data.db")).toStdString(), problem);
        const auto earlier = store ? store->earlier(key.toStdString()) : std::nullopt;
        return earlier ? earlier->size() : 0;
    }
    static const QString Words;

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void staysAfterClosing()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeProject(app);
            QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20"), QStringLiteral("Sleep")));
            QCOMPARE(app.page(), QStringLiteral("chart"));
            QCOMPARE(app.memory()->message(), QStringLiteral("Saved as background: \u201c%1\u201d.").arg(Words));
            QVERIFY(enter(app, QStringLiteral("A calm time"), QStringLiteral("2026-02-10"), {}));
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("First")));
        QCOMPARE(app.memory()->items().size(), 2);
        QCOMPARE(text(app, "text"), QStringLiteral("\u201c%1\u201d").arg(Words));
        QCOMPARE(text(app, "dates"), QStringLiteral("Feb 1, 2026 to Feb 20, 2026"));
        QCOMPARE(text(app, "about"), QStringLiteral("Sleep"));
        QCOMPARE(text(app, "dates", 1), QStringLiteral("Feb 10, 2026 to Mar 1, 2026, still going when you last said so"));
        // It is marked in My data too, and is no data set.
        QVERIFY(held(app, Words)[QStringLiteral("about")].toString().startsWith(QStringLiteral("From memory")));
        QVERIFY(!app.log()->things().isEmpty());
        for (const QVariant &thing : app.log()->things())
            QVERIFY(thing.toMap()[QStringLiteral("name")] != Words);
    }

    // An app that can't tell what is from memory would show it unmarked.
    void olderAppsLeaveItAlone()
    {
        const auto format = [](const QTemporaryDir &folder) {
            QFile file(folder.filePath(QStringLiteral("my-data/my-data.db")));
            // Where SQLite keeps PRAGMA user_version.
            return file.open(QIODevice::ReadOnly) && file.seek(60) ? file.read(4).toHex() : QByteArray();
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        QCOMPARE(format(folder), QByteArray("00000001"));
        QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20")));
        QCOMPARE(format(folder), QByteArray("00000003"));
    }

    // No answer and no day changes, whatever is written down.
    void isBackgroundOnly()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        app.addLayer(QStringLiteral("data:") + keyOf(app, QStringLiteral("Sleep")));
        const QVariant layers = app.layers();
        const auto series = app.measureSeries(0).values;
        app.setAsYesNo(true);
        const QVariant rows = app.yesNo()->property("rows");
        const QVariantMap answer = app.yesNo()->answer();
        app.setAsYesNo(false);
        QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-28"), QStringLiteral("Sleep")));
        QVERIFY(app.memory()->counting().isEmpty());
        QVERIFY(app.memory()->answer().isEmpty());
        QCOMPARE(app.layers(), layers);
        QVERIFY(app.measureSeries(0).values == series);
        app.setAsYesNo(true);
        QCOMPARE(app.yesNo()->property("rows"), rows);
        QCOMPARE(app.yesNo()->answer(), answer);
    }

    void countsOnceAndOnlyWhenAsked()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-28"), QStringLiteral("Sleep")));
        const QString key = text(app, "key");
        MemoryModel *memory = app.memory();
        memory->show(key, QStringLiteral("chart"));
        memory->count(); // not before the question
        QVERIFY(memory->counting().isEmpty());
        QCOMPARE(memory->whyNot(), QString());
        memory->ask();
        QCOMPARE(memory->step(), QStringLiteral("question"));
        QCOMPARE(memory->question()[QStringLiteral("inside")].toInt(), 24);
        QCOMPARE(memory->question()[QStringLiteral("others")].toInt(), 31);
        QCOMPARE(memory->question()[QStringLiteral("leftOut")].toString(),
                 QStringLiteral("4 days are left out, because Sleep was recorded then."));
        memory->count();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(memory->counting(), key);
        const QVariantMap answer = memory->answer();
        QCOMPARE(answer[QStringLiteral("verdict")].toString(), QStringLiteral("Relies on memory, not on records"));
        QVERIFY(answer[QStringLiteral("sentence")].toString().contains(Words));
        const QVariantList groups = answer[QStringLiteral("groups")].toList();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups[0].toMap()[QStringLiteral("days")].toString(), QStringLiteral("24 days, from memory"));
        QCOMPARE(groups[0].toMap()[QStringLiteral("remembered")].toBool(), true);
        QCOMPARE(groups[1].toMap()[QStringLiteral("remembered")].toBool(), false);
        // Leaving the chart ends it, and nothing of it was saved.
        app.editData();
        QVERIFY(memory->counting().isEmpty());
        app.showChart();
        QVERIFY(memory->counting().isEmpty());
        memory->show(key, QStringLiteral("chart"));
        memory->ask();
        QCOMPARE(memory->step(), QStringLiteral("question")); // it asks again
        memory->count();
        memory->stopCounting();
        QVERIFY(memory->counting().isEmpty());
        // And another project starts without it.
        memory->show(key, QStringLiteral("chart"));
        memory->ask();
        memory->count();
        app.openProject(idOf(app, QStringLiteral("First")));
        QVERIFY(memory->counting().isEmpty());
    }

    void someAreAlwaysBackground()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        MemoryModel *memory = app.memory();
        QVERIFY(enter(app, QStringLiteral("I felt good"), QStringLiteral("2026-02-01"), QStringLiteral("2026-02-28"), QStringLiteral("Mood")));
        memory->show(text(app, "key"), QStringLiteral("chart"));
        QVERIFY(memory->whyNot().contains(QStringLiteral("itself")));
        memory->ask();
        QCOMPARE(memory->step(), QStringLiteral("one"));
        QVERIFY(enter(app, QStringLiteral("Short sleep"), QStringLiteral("2026-02-10"), QStringLiteral("2026-02-15"), QStringLiteral("Sleep")));
        memory->show(text(app, "key", 1), QStringLiteral("chart"));
        QVERIFY(memory->whyNot().startsWith(QStringLiteral("On 4 days of the chart there are records of Sleep")));
        QVERIFY(enter(app, QStringLiteral("Long ago"), QStringLiteral("2020-02-01"), QStringLiteral("2020-02-28")));
        const QString key = text(app, "key", 2);
        memory->show(key, QStringLiteral("chart"));
        QVERIFY(memory->whyNot().contains(QStringLiteral("too few days")));
        QVERIFY(memory->place(key)[QStringLiteral("outside")].toString().startsWith(QStringLiteral("Before these dates")));
    }

    void bandFollowsTheDates()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        QVERIFY(enter(app, Words, QStringLiteral("2025-12-01"), QStringLiteral("2026-01-30")));
        const QVariantMap all = app.memory()->place(text(app, "key"));
        QCOMPARE(all[QStringLiteral("left")].toDouble(), 0.0);
        QCOMPARE(all[QStringLiteral("width")].toDouble(), 30.0 / 59);
        app.memory()->setDays(7); // the last 7 days
        QVERIFY(app.memory()->place(text(app, "key")).contains(QStringLiteral("outside")));
        QCOMPARE(app.memory()->on(*Day::from(2026, 1, 2)), QStringLiteral("From memory: \u201c%1\u201d").arg(Words));
        QCOMPARE(app.memory()->on(*Day::from(2026, 2, 2)), QString());
    }

    void growsOnlyWhenConfirmed()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeProject(app);
            QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), {}));
            QVERIFY(app.memory()->openItems().isEmpty()); // the user said so today
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("First")));
        onDay(app, 3, 9);
        QCOMPARE(app.memory()->openItems().size(), 1);
        QVERIFY(text(app, "dates").startsWith(QStringLiteral("Feb 1, 2026 to Mar 1, 2026")));
        const QString key = text(app, "key");
        // Other words say nothing new about how long it lasted.
        app.memory()->show(key, QStringLiteral("chart"));
        app.memory()->change();
        app.memory()->enter(QStringLiteral("text"), QStringLiteral("Good sleep"));
        QVERIFY(app.memory()->save());
        QCOMPARE(text(app, "day"), QStringLiteral("Mar 1, 2026"));
        app.memory()->stillTrue(key);
        QCOMPARE(text(app, "day"), QStringLiteral("Mar 9, 2026"));
        QVERIFY(app.memory()->openItems().isEmpty());
        // And it ends on a day that the user picks.
        onDay(app, 3, 20);
        app.showLog();
        app.memory()->ended(key);
        QCOMPARE(app.memory()->form()[QStringLiteral("stillGoing")].toBool(), false);
        app.memory()->enter(QStringLiteral("last"), QStringLiteral("2026-03-12"));
        QVERIFY(app.memory()->save());
        QCOMPARE(app.page(), QStringLiteral("log"));
        QCOMPARE(text(app, "dates"), QStringLiteral("Feb 1, 2026 to Mar 12, 2026"));
        QVERIFY(app.memory()->openItems().isEmpty());
        // What it said before is still in My data.
        QVERIFY(earlierCount(folder, key) >= 3);
    }

    void deletedComesBack()
    {
        QTemporaryDir folder;
        QString key;
        {
            AppModel app(folder.path());
            makeProject(app);
            QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20"), QStringLiteral("Sleep")));
            key = text(app, "key");
            app.memory()->show(key, QStringLiteral("chart"));
            app.memory()->remove();
            QVERIFY(app.memory()->items().isEmpty());
            QVERIFY(app.memory()->canUndo());
            app.memory()->undo();
            QCOMPARE(text(app, "dates"), QStringLiteral("Feb 1, 2026 to Feb 20, 2026"));
            app.memory()->show(key, QStringLiteral("chart"));
            app.memory()->remove();
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("First")));
        QVERIFY(app.memory()->items().isEmpty());
        // Saving something else leaves it where it is.
        QVERIFY(enter(app, QStringLiteral("Another"), QStringLiteral("2026-02-01"), QStringLiteral("2026-02-02")));
        QCOMPARE(held(app, Words)[QStringLiteral("deleted")].toBool(), true);
        app.bringBackMemory(key);
        QCOMPARE(app.memory()->items().size(), 2);
        QCOMPARE(text(app, "about"), QStringLiteral("Sleep"));
        QCOMPARE(held(app, Words)[QStringLiteral("deleted")].toBool(), false);
    }

    void otherChangesLeaveItAlone()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeProject(app);
            QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20"), QStringLiteral("Sleep")));
            app.memory()->show(text(app, "key"), QStringLiteral("chart"));
            app.memory()->setShown(false);
            app.editData();
            app.tidy()->columns()->setName(1, QStringLiteral("Hours of sleep"));
            QVERIFY(app.finishTidy());
            app.importFile(write("Date,Coffee\n2026-01-01,1\n2026-01-02,2\n", QStringLiteral("more.csv")));
            QVERIFY(app.finishTidy());
            app.finishChoosing();
            app.editProject(idOf(app, QStringLiteral("First")), QStringLiteral("Renamed"), {});
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("Renamed")));
        QCOMPARE(app.memory()->items().size(), 1);
        QCOMPARE(item(app)[QStringLiteral("shown")].toBool(), false);
        QCOMPARE(text(app, "about"), QStringLiteral("Hours of sleep"));
    }

    void projectsShareIt()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeProject(app);
            QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20"), QStringLiteral("Sleep")));
            QVERIFY(enter(app, QStringLiteral("Only mine"), QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20"), {}, true));
            const QStringList chosen{keyOf(app, QStringLiteral("Mood")), keyOf(app, Words)};
            app.createProject(QStringLiteral("Second"));
            QStringList offered;
            for (const QVariant &one : app.myData()->offered())
                offered.append(one.toMap()[QStringLiteral("name")].toString());
            QVERIFY(offered.contains(Words));
            QVERIFY(!offered.contains(QStringLiteral("Only mine")));
            QCOMPARE(app.useData(chosen), QString());
            // Hiding is for this project, and the words are for both.
            app.memory()->show(text(app, "key"), QStringLiteral("chart"));
            app.memory()->setShown(false);
            app.memory()->change();
            app.memory()->enter(QStringLiteral("text"), QStringLiteral("Good sleep"));
            QVERIFY(app.memory()->save());
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("Second")));
        QCOMPARE(app.memory()->items().size(), 1);
        QCOMPARE(item(app)[QStringLiteral("shown")].toBool(), false);
        QCOMPARE(text(app, "about"), QStringLiteral("Sleep")); // which this project does not use
        app.openProject(idOf(app, QStringLiteral("First")));
        QCOMPARE(app.memory()->items().size(), 2);
        QCOMPARE(item(app)[QStringLiteral("shown")].toBool(), true);
        QCOMPARE(text(app, "text"), QStringLiteral("\u201cGood sleep\u201d"));
    }

    void canBeDeletedForGood()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        QVERIFY(enter(app, Words, QStringLiteral("2026-02-01"), QStringLiteral("2026-02-20")));
        app.askToDelete(text(app, "key"));
        app.deleteData(QStringLiteral("delete this data"));
        QVERIFY(app.memory()->items().isEmpty());
        QVERIFY(held(app, Words).isEmpty());
        QVERIFY(!held(app, QStringLiteral("Mood")).isEmpty());
    }

    // Two data sets become one, and what is remembered about it stays about it.
    void joinedDataKeepsIt()
    {
        QTemporaryDir folder;
        saveIn(folder, R"({"id":"a","name":"A","main":"m","dataSets":[
            {"id":"m","name":"Mood","kind":"mood","combine":"average","records":[["2026-02-01","0.5"]]},
            {"id":"pill","name":"Stretch pill","kind":"medication","combine":"average","source":"Apple Health","column":"Stretch pill",
             "records":[["2026-02-01T08:00:00.000","taken"]]},
            {"id":"own","name":"Stretching","kind":"yes-no","combine":"last","records":[["2026-02-03","yes"]]}]})");
        AppModel app(folder.path());
        app.openProject(QStringLiteral("a"));
        onDay(app, 3, 1);
        QVERIFY(enter(app, Words, QStringLiteral("2026-01-01"), QStringLiteral("2026-01-20"), QStringLiteral("Stretch pill")));
        QVERIFY(enter(app, QStringLiteral("Stretched a lot"), QStringLiteral("2026-01-01"), QStringLiteral("2026-01-20"),
                      QStringLiteral("Stretching")));
        app.editData();
        QCOMPARE(app.countDoses(QStringLiteral("pill"), QStringLiteral("Stretching"), 1), QString());
        for (int start = 0; start < 2; ++start) {
            AppModel again(folder.path());
            AppModel &now = start ? again : app;
            now.openProject(QStringLiteral("a"));
            QCOMPARE(now.memory()->items().size(), 2);
            QCOMPARE(text(now, "about"), QStringLiteral("Stretching"));
            QCOMPARE(text(now, "about", 1), QStringLiteral("Stretching"));
        }
    }

    // The example can lose all of its data and come back.
    void theExampleKeepsIt()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        onDay(app, 3, 1);
        QVERIFY(enter(app, Words, QStringLiteral("2026-01-01"), QStringLiteral("2026-01-20")));
        while (app.mainMeasure()) {
            app.askToDelete(toQt(app.mainMeasure()->id));
            app.deleteData(QStringLiteral("delete this data"));
        }
        app.showProjects();
        app.openSample();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.memory()->items().size(), 1);
    }

    void saysWhatIsMissing()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeProject(app);
        QVERIFY(!enter(app, QStringLiteral("  "), QStringLiteral("nonsense"), QStringLiteral("2026-02-20")));
        QCOMPARE(app.memory()->errors().keys(), QStringList({QStringLiteral("first"), QStringLiteral("text")}));
        QVERIFY(!enter(app, Words, QStringLiteral("2026-02-20"), QStringLiteral("2026-02-01")));
        QCOMPARE(app.memory()->errors().keys(), QStringList(QStringLiteral("last")));
        QVERIFY(!enter(app, Words, QStringLiteral("2026-02-20"), QStringLiteral("2026-04-01"))); // not yet
        QVERIFY(app.memory()->items().isEmpty());
        app.memory()->enterLast(14);
        QVERIFY(app.memory()->isLast(14));
        QCOMPARE(app.memory()->form()[QStringLiteral("first")].toString(), LogModel::dayText(*Day::from(2026, 2, 16)));
    }
};

const QString TestMemory::Words = QStringLiteral("I have been sleeping well");

QTEST_GUILESS_MAIN(TestMemory)
#include "test_memory.moc"
