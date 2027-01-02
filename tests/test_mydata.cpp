// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Data that several projects share: using it, taking it out, and deleting it for good.

#include "convert.h"
#include "helpers.h"
#include "store.h"

#include <QTest>

using namespace basset;

class TestMyData : public QObject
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
    // What My data says about it.
    static QVariantMap item(AppModel &app, const QString &name)
    {
        for (const QVariant &one : app.myData()->items()) {
            if (one.toMap()[QStringLiteral("name")] == name)
                return one.toMap();
        }
        return {};
    }
    static QString keyOf(AppModel &app, const QString &name) { return item(app, name)[QStringLiteral("key")].toString(); }
    static QStringList offered(AppModel &app)
    {
        QStringList names;
        for (const QVariant &one : app.myData()->offered())
            names.append(one.toMap()[QStringLiteral("name")].toString());
        return names;
    }
    static QString holds(const AppModel &app, const QString &project)
    {
        for (const QVariant &one : app.projects()) {
            if (one.toMap()[QStringLiteral("name")] == project)
                return one.toMap()[QStringLiteral("holds")].toString();
        }
        return {};
    }
    static std::string texts(const DataSet *set)
    {
        std::string all;
        for (const Record &record : set ? set->records : std::vector<Record>())
            all += record.text + ' ';
        return all;
    }
    // "First" has mood and sleep, and "Second" uses the same mood.
    static void makeTwo(AppModel &app)
    {
        app.createProject(QStringLiteral("First"));
        app.importFile(write("Date,Mood,Sleep\n2026-01-01,5,7\n2026-01-02,6,8\n2026-01-03,4,6\n"));
        app.tidy()->columns()->setCombine(0, int(Combine::Highest));
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.createProject(QStringLiteral("Second"));
        QCOMPARE(offered(app), QStringList({QStringLiteral("Mood"), QStringLiteral("Sleep")}));
        QCOMPARE(app.useData({keyOf(app, QStringLiteral("Mood"))}), QString());
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
    }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void entriesCountInEveryProject()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeTwo(app);
            const QString mood = keyOf(app, QStringLiteral("Mood"));
            QVERIFY(app.measureReading().combine == Combine::Highest); // a start
            // How it is shown is for this project only, and what it is called for all.
            app.editData();
            app.tidy()->columns()->setCombine(0, int(Combine::Lowest));
            app.tidy()->columns()->setAsYesNo(0, true);
            app.tidy()->columns()->setName(0, QStringLiteral("Feeling"));
            QVERIFY(app.finishTidy());
            app.showEntries(mood);
            QVERIFY(app.log()->correct(0, QStringLiteral("2026-01-01"), {}, QStringLiteral("1")).isEmpty());
        }
        AppModel app(folder.path());
        app.openProject(idOf(app, QStringLiteral("First")));
        QCOMPARE(holds(app, QStringLiteral("First")), QStringLiteral("Feeling, Sleep"));
        QCOMPARE(texts(app.mainMeasure()), std::string("1 6 4 "));
        QCOMPARE(app.mainMeasure()->replaced.size(), size_t(1));
        QVERIFY(!app.asYesNo());
        QVERIFY(app.measureReading().combine == Combine::Highest);
        QCOMPARE(item(app, QStringLiteral("Feeling"))[QStringLiteral("used")].toString(), QStringLiteral("Used in First, Second."));
        QCOMPARE(item(app, QStringLiteral("Feeling"))[QStringLiteral("others")].toString(), QStringLiteral("Second"));
        QCOMPARE(item(app, QStringLiteral("Feeling"))[QStringLiteral("about")].toString(),
                 QStringLiteral("From test.csv \u00b7 3 entries \u00b7 Jan 1, 2026 to Jan 3, 2026"));
        app.openProject(idOf(app, QStringLiteral("Second")));
        QVERIFY(app.asYesNo());
        QVERIFY(app.mainMeasure()->reading.combine == Combine::Lowest);
        QCOMPARE(texts(app.mainMeasure()), std::string("1 6 4 "));
    }

    void undoLeavesNoTrace()
    {
        QTemporaryDir folder;
        const auto entries = [&](const QString &name) {
            ProjectStore store(folder.path());
            const DataSet *set = nullptr;
            for (const DataSet &one : store.projects().first().dataSets)
                set = toQt(one.reading.name) == name ? store.projects().first().find(one.id) : set;
            return set ? texts(set) + std::to_string(set->replaced.size()) : std::string("none");
        };
        AppModel app(folder.path());
        app.createProject(QStringLiteral("First"));
        QVERIFY(app.log()->create(QStringLiteral("Walk"), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
        QCOMPARE(app.myData()->items().size(), 1);
        app.log()->undo(); // it was made for this entry, so it goes too
        QCOMPARE(app.myData()->items().size(), 0);

        QVERIFY(app.log()->create(QStringLiteral("Walk"), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
        const QString walk = keyOf(app, QStringLiteral("Walk"));
        app.log()->setWhen(QStringLiteral("2026-01-05"), QStringLiteral("8:00"));
        QVERIFY(app.log()->log(walk, QStringLiteral("no")));
        app.log()->undo();
        QCOMPARE(entries(QStringLiteral("Walk")), std::string("yes 0"));
        // Instead of another one, which then comes back as the same record.
        QVERIFY(app.log()->log(walk, QStringLiteral("no")));
        const auto id = app.mainMeasure()->records[0].id;
        QVERIFY(!app.log()->log(walk, QStringLiteral("yes")));
        app.log()->settle(true);
        QCOMPARE(entries(QStringLiteral("Walk")), std::string("yes yes 1"));
        app.log()->undo();
        QCOMPARE(entries(QStringLiteral("Walk")), std::string("no yes 0"));
        QCOMPARE(app.mainMeasure()->records[0].id, id);
    }

    void takingOutAndDeleting()
    {
        QTemporaryDir folder;
        const auto bytesIn = [&](const QByteArray &what) {
            int files = 0;
            for (const QString &place : {QStringLiteral("my-data"), QStringLiteral("my-data/copies")}) {
                for (const QFileInfo &info : QDir(folder.filePath(place)).entryInfoList(QDir::Files)) {
                    QFile file(info.filePath());
                    files += file.open(QIODevice::ReadOnly) && file.readAll().contains(what);
                }
            }
            return files;
        };
        {
            AppModel app(folder.path());
            makeTwo(app);
        }
        AppModel app(folder.path()); // which made a copy, as every day
        QCOMPARE(bytesIn("Sleep"), 2);
        app.openProject(idOf(app, QStringLiteral("Second")));
        const QString mood = keyOf(app, QStringLiteral("Mood"));
        app.editData();
        app.takeOut(mood);
        QCOMPARE(app.page(), QStringLiteral("import")); // the project is empty now
        QCOMPARE(holds(app, QStringLiteral("First")), QStringLiteral("Mood, Sleep"));
        QCOMPARE(offered(app).size(), 2);
        QCOMPARE(app.useData({mood}), QString());

        // Nothing is deleted before the words are there.
        app.askToDelete(mood);
        QVERIFY(app.deleting()[QStringLiteral("used")].toString().contains(QStringLiteral("First, Second")));
        QVERIFY(!app.isRightToDelete(QString()));
        app.deleteData(QStringLiteral("delete this"));
        QCOMPARE(app.myData()->items().size(), 2);
        app.keepData();
        app.deleteData(QStringLiteral("delete this data")); // there is no question now
        QCOMPARE(app.myData()->items().size(), 2);
        app.askToDelete(mood);
        QVERIFY(app.isRightToDelete(QStringLiteral(" Delete this  data ")));
        app.deleteData(QStringLiteral("delete this data"));
        QVERIFY(app.deleting().isEmpty());
        QVERIFY(app.problem().isEmpty());
        QCOMPARE(holds(app, QStringLiteral("First")), QStringLiteral("Sleep"));
        QCOMPARE(holds(app, QStringLiteral("Second")), QString());
        QCOMPARE(bytesIn("Mood"), 0);
        QCOMPARE(bytesIn("Sleep"), 2);
        QCOMPARE(holds(AppModel(folder.path()), QStringLiteral("First")), QStringLiteral("Sleep"));
    }

    void onlyInOneProject()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Third"));
        QVERIFY(app.log()->create(QStringLiteral("Diary"), QStringLiteral("note"), {}, QStringLiteral("a")));
        const QString diary = keyOf(app, QStringLiteral("Diary"));
        app.setOnlyHere(diary, true);
        QCOMPARE(item(app, QStringLiteral("Diary"))[QStringLiteral("onlyIn")].toString(), QStringLiteral("Third"));
        app.createProject(QStringLiteral("Other"));
        QCOMPARE(offered(app), QStringList());
        // Its name doesn't get out either.
        QVERIFY(app.log()->create(QStringLiteral("Diary"), QStringLiteral("note"), {}, QStringLiteral("b")));
        app.createProject(QStringLiteral("Empty"));
        QCOMPARE(offered(app).size(), 1);
        QVERIFY(!app.log()->create(QStringLiteral("Diary"), QStringLiteral("note"), {}, QStringLiteral("c")));
        QVERIFY(app.log()->newNameError().contains(QStringLiteral("My data")));

        // The project can go and come back, and its data stays the whole time.
        const QString third = idOf(app, QStringLiteral("Third"));
        app.deleteProject(third);
        QCOMPARE(app.projects().size(), 2);
        QCOMPARE(app.myData()->items().size(), 2);
        QCOMPARE(app.createProject(QStringLiteral("Third")), QString()); // the name is free again
        QCOMPARE(app.myData()->deletedProjects().size(), 1);
        app.bringBackProject(third);
        QCOMPARE(app.myData()->deletedProjects().size(), 0);
        QCOMPARE(holds(app, QStringLiteral("Third 2")), QStringLiteral("Diary"));
        app.shareWithAll(diary);
        app.openProject(idOf(app, QStringLiteral("Empty")));
        QCOMPARE(offered(app).size(), 2);
        // Two with one name can't be told apart.
        QVERIFY(!app.useData({diary, app.myData()->offered()[0].toMap()[QStringLiteral("key")].toString(),
                              app.myData()->offered()[1].toMap()[QStringLiteral("key")].toString()}).isEmpty());
        QVERIFY(!app.hasData());
    }

    // The list on the import screen: what is ticked stays until it is used.
    void theOfferedOnesAreTicked()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeTwo(app);
        app.createProject(QStringLiteral("Third"));
        QCOMPARE(app.page(), QStringLiteral("import"));
        PickList &list = *app.offerList();
        QCOMPARE(list.total(), 2);
        QVERIFY(list.ticked().isEmpty());
        const QString mood = keyOf(app, QStringLiteral("Mood"));
        list.tick(mood);
        QCOMPARE(list.ticked(), QStringList(mood));
        list.setSearch(QStringLiteral("sleep")); // out of sight is not taken off
        QCOMPARE(list.found(), 1);
        QCOMPARE(list.ticked(), QStringList(mood));
        list.tick(mood);
        QVERIFY(list.ticked().isEmpty());
        list.tickAll();
        QCOMPARE(list.ticked().size(), 2);
        list.tickAll();
        QVERIFY(list.ticked().isEmpty());
        list.tickAll();

        // When it can't be saved, the ticks are still there for another try.
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        QString error;
        other->change([&] { // nobody else can write in the meantime
            error = app.useData(list.ticked());
            return true;
        });
        QVERIFY(!error.isEmpty());
        QVERIFY(!app.hasData());
        app.closeProblem();
        QCOMPARE(list.ticked().size(), 2);
        QCOMPARE(app.useData(list.ticked()), QString());
        QVERIFY(app.hasData());
        app.showImport();
        QCOMPARE(list.total(), 0);
        QVERIFY(list.ticked().isEmpty());
    }

    void importsFindWhatIsThere()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeTwo(app);
        // The same sleep with one more night, into the project that doesn't use it yet.
        app.importFile(write("Date,Sleep\n2026-01-01,7\n2026-01-02,8\n2026-01-03,6\n2026-01-04,9\n", QStringLiteral("later.csv")));
        const QVariantMap match = app.tidy()->columns()->index(0).data(ColumnsModel::MatchRole).toMap();
        QCOMPARE(match[QStringLiteral("name")].toString(), QStringLiteral("Sleep"));
        QVERIFY(match[QStringLiteral("text")].toString().contains(QStringLiteral("My data")));
        QVERIFY(!app.tidy()->nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(app, QStringLiteral("Second")), QStringLiteral("Mood, Sleep"));
        QCOMPARE(app.myData()->items().size(), 2);
        QVERIFY(item(app, QStringLiteral("Sleep"))[QStringLiteral("about")].toString().contains(QStringLiteral("4 entries")));

        // Nothing new for My data can still be new for a project.
        app.createProject(QStringLiteral("Third"));
        app.importFile(write("Date,Mood\n2026-01-01,5\n2026-01-02,6\n2026-01-03,4\n"));
        QVERIFY(!app.tidy()->nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        QCOMPARE(app.myData()->items().size(), 2);
        // Or it becomes one of its own.
        app.createProject(QStringLiteral("Fourth"));
        app.importFile(write("Date,Mood\n2026-01-01,5\n2026-01-02,6\n2026-01-03,4\n"));
        app.tidy()->columns()->setJoin(0, int(Join::Separate));
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(app, QStringLiteral("Fourth")), QStringLiteral("Mood 2"));
    }

    void anotherKindStartsAnew()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        makeTwo(app);
        const auto change = [&](const QString &name, const std::function<void(DataSet &)> &how) {
            ProjectStore store(folder.path());
            Project project = *store.find(idOf(app, name));
            how(project.dataSets[0]);
            QCOMPARE(store.save(project), QString());
        };
        change(QStringLiteral("Second"), [](DataSet &set) { set.reading.yes.from = 2; set.reading.asYesNo = true; });
        // Left out in one project, it is still there in the other.
        change(QStringLiteral("First"), [](DataSet &set) { set.reading.kind = Kind::LeaveOut; });
        const auto second = [&] { return ProjectStore(folder.path()).find(idOf(app, QStringLiteral("Second")))->dataSets[0].reading; };
        QVERIFY(second().kind == Kind::Mood && second().yes.from == 2.0);
        change(QStringLiteral("First"), [](DataSet &set) { set.reading.kind = Kind::Number; set.reading.combine = Combine::Total; });
        QVERIFY(second().kind == Kind::Number && !second().yes.from && second().combine == Combine::Total && second().asYesNo);
    }

    void joinedInEveryProject()
    {
        QTemporaryDir folder;
        saveIn(folder, R"({"id":"a","name":"A","main":"m","layers":["data:pill","data:own"],"dataSets":[
            {"id":"m","name":"Mood","kind":"mood","combine":"average","records":[["2026-03-01","0.5"]]},
            {"id":"pill","name":"Stretch pill","kind":"medication","combine":"average","source":"Apple Health","column":"Stretch pill",
             "records":[["2026-03-01T08:00:00.000","taken"],["2026-03-02T08:00:00.000","skipped"]]},
            {"id":"own","name":"Stretching","kind":"yes-no","combine":"last","records":[["2026-03-03","yes"]]}]})");
        AppModel app(folder.path());
        app.createProject(QStringLiteral("B"));
        QCOMPARE(app.useData({QStringLiteral("own")}), QString());
        const QString other = idOf(app, QStringLiteral("B"));
        app.openProject(QStringLiteral("a"));
        app.editData();
        app.setOnlyHere(QStringLiteral("pill"), true);
        QVERIFY(app.countDoses(QStringLiteral("pill"), QStringLiteral("Stretching"), 1).contains(QStringLiteral("also used in B")));
        app.setOnlyHere(QStringLiteral("pill"), false);
        QCOMPARE(app.countDoses(QStringLiteral("pill"), QStringLiteral("Stretching"), 1), QString());
        for (int start = 0; start < 2; ++start) {
            AppModel again(folder.path());
            AppModel &now = start ? again : app;
            QCOMPARE(now.myData()->items().size(), 2);
            now.openProject(other);
            QCOMPARE(now.measureName(), QStringLiteral("Stretching"));
            QCOMPARE(texts(now.mainMeasure()), std::string("taken skipped yes "));
            QVERIFY(now.measureReading().combine == Combine::Total);
        }
    }

    void theExampleKeepsToItself()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        const auto count = app.myData()->items().size();
        app.createProject(QStringLiteral("Mine"));
        QCOMPARE(offered(app), QStringList());
        app.deleteProject(idOf(app, QStringLiteral("Made-up example")));
        app.openSample(); // the same one again
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.projects().size(), 2);
        QCOMPARE(app.myData()->items().size(), count);
    }

    void aDamagedFileIsPutAside()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            makeTwo(app);
        }
        { AppModel app(folder.path()); } // makes a copy
        const QString path = folder.filePath(QStringLiteral("my-data/my-data.db"));
        const QByteArray damaged(5000, 'x');
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(damaged);
        file.close();
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 0);
        QVERIFY(app.hasCopy());
        QVERIFY(app.notice().contains(QStringLiteral("damaged")));
        // Nothing is saved over it.
        app.createProject(QStringLiteral("New"));
        QVERIFY(!app.problem().isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), damaged);
        file.close();
        app.closeProblem();
        app.useCopy();
        QVERIFY(app.problem().isEmpty());
        QVERIFY(!app.hasCopy());
        QCOMPARE(app.notice(), QString());
        QCOMPARE(app.projects().size(), 2);
        QCOMPARE(QDir(folder.filePath(QStringLiteral("my-data"))).entryList({QStringLiteral("my-data-damaged-*")}).size(), 1);
        QCOMPARE(app.createProject(QStringLiteral("New")), QString());
        QCOMPARE(app.projects().size(), 3);
    }
};

QTEST_GUILESS_MAIN(TestMyData)
#include "test_mydata.moc"
