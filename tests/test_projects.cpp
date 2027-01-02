// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Keeping, arranging and changing projects.

#include "helpers.h"

#include <QTest>

using namespace basset;

class TestProjects : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // The same units and dates on every computer.
        QLocale::setDefault(QLocale::c());
    }

    void importsAndReopens()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            QVERIFY(!app.createProject(QStringLiteral("  ")).isEmpty());
            QCOMPARE(app.page(), QStringLiteral("projects"));
            QCOMPARE(app.createProject(QStringLiteral("Mine")), QString());
            QCOMPARE(app.page(), QStringLiteral("import"));
            QVERIFY(!app.createProject(QStringLiteral("mine")).isEmpty()); // the name is taken

            app.importFile(write("Date,Sleep,Mood\n2026-01-01,7,5\n2026-01-02,8,6\n"));
            QCOMPARE(app.page(), QStringLiteral("tidy"));
            QVERIFY(!app.hasData()); // nothing is saved before the user says so
            QVERIFY(app.finishTidy());
            QCOMPARE(app.page(), QStringLiteral("choose")); // the file is saved by now
            app.finishChoosing();
            QCOMPARE(app.page(), QStringLiteral("chart"));
            QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        }
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 1);
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));

        // Later changes keep the records and are saved too.
        app.editData();
        app.tidy()->columns()->setName(rowNamed(app.tidy()->columns(), QStringLiteral("Sleep")), QStringLiteral("Rest"));
        for (const QVariant &choice : app.tidy()->mainChoices()) {
            if (choice.toMap()[QStringLiteral("name")] == QStringLiteral("Rest"))
                app.tidy()->setMainKey(choice.toMap()[QStringLiteral("key")].toString());
        }
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Rest"));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(2));

        // A second file kept separate gets names that are free, and the main measure
        // stays.
        app.importFile(write("Date,Mood\n2026-02-01,7\n"));
        QCOMPARE(rowNamed(app.tidy()->columns(), QStringLiteral("Mood 2")), 0);
        app.tidy()->columns()->setJoin(0, int(Join::Separate));
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Rest"));

        app.deleteProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(AppModel(folder.path()).projects().size(), 0);
    }

    // Changing a project keeps what a newer version of the app saved in it.
    void keepsWhatNewerAppsSave()
    {
        QTemporaryDir folder;
        saveIn(folder, R"({"id":"p","name":"Newer","main":"d","created":"","dataSets":[)"
                       R"({"id":"d","name":"Mood","kind":"mood","combine":"average","recipe":"How I felt",)"
                       R"("records":[["2026-01-01","5"]]}],"city":{"name":"Oslo","latitude":59.5,"longitude":10.5},)"
                       R"("layers":["moonlight"],"description":"Mine","goal":"Rest"})");
        AppModel app(folder.path());
        app.openProject(QStringLiteral("p"));
        app.addLayer(QStringLiteral("daylight"));
        app.editData();
        app.tidy()->columns()->setName(0, QStringLiteral("Feeling"));
        QVERIFY(app.finishTidy());
        app.importFile(write("Date,Sleep\n2026-01-01,7\n"));
        QVERIFY(app.finishTidy());
        const std::string saved = writeProject(*ProjectStore(folder.path()).find(QStringLiteral("p")));
        for (const char *kept : {R"("name":"Feeling")", R"("name":"Sleep")", R"("recipe":"How I felt")",
                                 R"("layers":["daylight","moonlight"])", R"("description":"Mine")", R"("goal":"Rest")"})
            QVERIFY2(saved.find(kept) != std::string::npos, kept);
    }

    void takesOutOneDataSet()
    {
        QTemporaryDir folder;
        const auto takeOutNamed = [](AppModel &app, const QString &name) {
            const int row = rowNamed(app.tidy()->columns(), name);
            app.takeOut(app.tidy()->columns()->index(row).data(ColumnsModel::KeyRole).toString());
        };
        const auto holds = [](const AppModel &app) {
            return app.projects()[0].toMap()[QStringLiteral("holds")].toString();
        };
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
            app.importFile(write("Date,Steps,Mood,Sleep\n2026-01-01,10,5,7\n2026-01-02,20,6,8\n"));
            takeOutNamed(app, QStringLiteral("Steps")); // nothing is saved yet, so nothing happens
            QCOMPARE(app.tidy()->columns()->rowCount(), 3);
            QVERIFY(app.finishTidy());

            // Taking out the main measure moves the chart to another one. What was typed
            // for the others stays, but is not saved yet.
            app.editData();
            app.tidy()->columns()->setName(rowNamed(app.tidy()->columns(), QStringLiteral("Sleep")), QStringLiteral("Rest"));
            takeOutNamed(app, QStringLiteral("Mood"));
            QCOMPARE(app.page(), QStringLiteral("data"));
            QCOMPARE(app.measureName(), QStringLiteral("Steps"));
            QCOMPARE(app.tidy()->columns()->rowCount(), 2);
            QCOMPARE(app.tidy()->mainChoices().size(), 2);
            QCOMPARE(holds(app), QStringLiteral("Steps, Sleep"));
            QCOMPARE(holds(AppModel(folder.path())), QStringLiteral("Steps, Sleep"));

            // The changes still reach the right data set.
            QVERIFY(app.finishTidy());
            QCOMPARE(holds(app), QStringLiteral("Steps, Rest"));
            app.takeOut(QStringLiteral("no such id"));
            QCOMPARE(holds(app), QStringLiteral("Steps, Rest"));

            app.editData();
            takeOutNamed(app, QStringLiteral("Steps"));
            QCOMPARE(app.mainMeasure()->records[0].text, std::string("7"));
            takeOutNamed(app, QStringLiteral("Rest"));
            QCOMPARE(app.page(), QStringLiteral("import"));
            QVERIFY(!app.hasData());
        }
        // The project is still there, empty, and all of the data is in My data.
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 1);
        QCOMPARE(holds(app), QString());
        QCOMPARE(app.myData()->items().size(), 3);
    }

    void foldersHoldProjects()
    {
        QTemporaryDir folder;
        const auto rows = [](AppModel &app) { // such as "Health, .Mood", a point for each level
            QStringList names;
            for (int row = 0; row < app.list()->rowCount(); ++row) {
                const QModelIndex at = app.list()->index(row);
                names.append(QString(at.data(ProjectList::DepthRole).toInt(), u'.')
                             + at.data(ProjectList::NameRole).toString());
            }
            return names.join(QStringLiteral(", "));
        };
        const auto idOf = [](AppModel &app, const QString &name) {
            for (int row = 0; row < app.list()->rowCount(); ++row) {
                const QModelIndex at = app.list()->index(row);
                if (at.data(ProjectList::NameRole) == name)
                    return at.data(ProjectList::IdRole).toString();
            }
            return QString();
        };
        {
            AppModel app(folder.path());
            ProjectList *list = app.list();
            QVERIFY(!list->createFolder(QStringLiteral(" "), {}).isEmpty());
            QCOMPARE(list->createFolder(QStringLiteral("Health"), {}), QString());
            QVERIFY(!list->createFolder(QStringLiteral("health"), {}).isEmpty()); // taken
            const QString health = idOf(app, QStringLiteral("Health"));
            QCOMPARE(list->createFolder(QStringLiteral("Sleep"), health), QString());
            const QString sleep = idOf(app, QStringLiteral("Sleep"));
            app.createProject(QStringLiteral("Naps"), sleep, QStringLiteral(" Short ones \n"));
            app.createProject(QStringLiteral("Gold"));
            QCOMPARE(rows(app), QStringLiteral("Health, .Sleep, ..Naps, Gold"));
            QCOMPARE(list->index(0).data(ProjectList::CountRole).toInt(), 1);
            QCOMPARE(list->index(2).data(ProjectList::DescriptionRole).toString(), QStringLiteral("Short ones"));
            QCOMPARE(list->index(2).data(ProjectList::OpenedRole).toString(), QStringLiteral("today"));

            // A folder can't go into itself, or next to one with its name.
            QVERIFY(!list->editFolder(health, QStringLiteral("Health"), sleep).isEmpty());
            QCOMPARE(list->places(health).size(), 1);
            QCOMPARE(list->places(sleep).size(), 2);
            QVERIFY(!list->editFolder(sleep, QStringLiteral("Health"), {}).isEmpty());

            QCOMPARE(list->moveProject(idOf(app, QStringLiteral("Gold")), health), QString());
            list->setFavorite(idOf(app, QStringLiteral("Gold")), true);
            QCOMPARE(rows(app), QStringLiteral("Favorites, Gold, Health, .Sleep, ..Naps"));
            QCOMPARE(list->index(2).data(ProjectList::CountRole).toInt(), 2);
            QCOMPARE(list->index(2).data(ProjectList::StarredRole).toInt(), 1);
            list->setOpen(list->index(0).data(ProjectList::IdRole).toString(), false);
            QCOMPARE(rows(app), QStringLiteral("Favorites, Health, .Sleep, ..Naps"));
            list->setOpen(sleep, false);
        }
        AppModel app(folder.path());
        QCOMPARE(rows(app), QStringLiteral("Favorites, Gold, Health, .Sleep"));
        QVERIFY(app.list()->index(1).data(ProjectList::FavoriteRole).toBool());

        // Deleting a folder never deletes a project.
        app.deleteFolder(idOf(app, QStringLiteral("Health")));
        QCOMPARE(rows(app), QStringLiteral("Favorites, Gold, Sleep"));
        app.deleteFolder(idOf(app, QStringLiteral("Sleep")));
        QCOMPARE(app.projects().size(), 2);
        // The others get a heading, so that they aren't taken for favorites.
        QCOMPARE(rows(app), QStringLiteral("Favorites, Gold, Other projects, Naps"));
        QCOMPARE(app.list()->matching(), 2);
        app.setFavorite(idOf(app, QStringLiteral("Gold")), false);
        QCOMPARE(app.list()->rowCount(), 2);
    }

    void projectsCanBeEdited()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
            app.importFile(write("Date,Mood\n2026-01-01,5\n"));
            QVERIFY(app.finishTidy());
            app.createProject(QStringLiteral("Other"));
            const QString id = app.projects()[0].toMap()[QStringLiteral("id")].toString();
            QVERIFY(!app.editProject(id, QStringLiteral("other"), {}).isEmpty()); // taken
            QVERIFY(!app.editProject(id, QString(), {}).isEmpty());
            QCOMPARE(app.editProject(id, QStringLiteral("mine"), QStringLiteral("One\nTwo")), QString());
            QCOMPARE(app.projectName(), QStringLiteral("Other")); // the open one is another
        }
        AppModel app(folder.path());
        app.list()->setSort(ProjectList::ByName);
        const QModelIndex first = app.list()->index(0);
        QCOMPARE(first.data(ProjectList::NameRole).toString(), QStringLiteral("mine"));
        QCOMPARE(first.data(ProjectList::DescriptionRole).toString(), QStringLiteral("One\nTwo"));
        QCOMPARE(first.data(ProjectList::HoldsRole).toString(), QStringLiteral("Mood"));
    }

    void theListCanBeNarrowed()
    {
        QTemporaryDir folder;
        const QDateTime today = QDateTime::currentDateTimeUtc();
        const auto add = [&](const QString &name, int daysAgo) {
            saveIn(folder, QStringLiteral("{\"id\":\"%1\",\"name\":\"%1\",\"created\":\"%2\"}")
                               .arg(name, today.addDays(-daysAgo).toString(Qt::ISODate)).toUtf8());
        };
        add(QStringLiteral("Caf\u00e9"), 500);
        add(QStringLiteral("Bread"), 100);
        add(QStringLiteral("Apples"), 2);

        AppModel app(folder.path());
        ProjectList *list = app.list();
        const auto names = [&] {
            QStringList names;
            for (int row = 0; row < list->rowCount(); ++row)
                names.append(list->index(row).data(ProjectList::NameRole).toString());
            return names.join(u' ');
        };
        // With no date of opening, the date of creation puts them in order.
        QCOMPARE(names(), QStringLiteral("Apples Bread Caf\u00e9"));
        app.openProject(QStringLiteral("Bread"));
        QCOMPARE(names(), QStringLiteral("Bread Apples Caf\u00e9"));
        list->setSort(ProjectList::ByCreated);
        QCOMPARE(names(), QStringLiteral("Apples Bread Caf\u00e9"));

        list->setSearch(QStringLiteral(" CAFE "));
        QCOMPARE(names(), QStringLiteral("Caf\u00e9"));
        list->setSearch({});
        list->setCreatedFilter(ProjectList::Older);
        QCOMPARE(names(), QStringLiteral("Caf\u00e9"));
        list->setCreatedFilter(ProjectList::Year);
        QCOMPARE(names(), QStringLiteral("Apples Bread"));
        list->setOpenedFilter(ProjectList::Week);
        QCOMPARE(names(), QStringLiteral("Bread"));
        list->setSearch(QStringLiteral("apples"));
        QCOMPARE(names(), QString());
        QCOMPARE(list->matching(), 0);
        QCOMPARE(list->total(), 3);
        list->clear();
        QCOMPARE(names(), QStringLiteral("Apples Bread Caf\u00e9"));

        // Every word has to be there, and the name of a folder counts.
        QCOMPARE(list->createFolder(QStringLiteral("Bakery"), {}), QString());
        list->moveProject(QStringLiteral("Bread"), list->index(0).data(ProjectList::IdRole).toString());
        list->setSearch(QStringLiteral("bakery bre"));
        QCOMPARE(names(), QStringLiteral("Bread"));
        QCOMPARE(list->index(0).data(ProjectList::PathRole).toString(), QStringLiteral("Bakery"));
    }

    void damagedFoldersLoseNoProject()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
        }
        QFile file(folder.filePath(QStringLiteral("my-data/library.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"format\": 1, \"fold");
        file.close();
        AppModel app(folder.path());
        QVERIFY(!app.notice().isEmpty());
        QCOMPARE(app.list()->rowCount(), 1);

        // The first change keeps a copy of the file, and the next ones have no need to.
        const auto copies = [&] {
            return QDir(folder.filePath(QStringLiteral("my-data"))).entryInfoList({QStringLiteral("library-*.json")});
        };
        QCOMPARE(copies().size(), 0);
        const QString id = app.list()->index(0).data(ProjectList::IdRole).toString();
        QCOMPARE(app.list()->setFavorite(id, true), QString());
        QCOMPARE(app.list()->setFavorite(id, false), QString());
        QCOMPARE(copies().size(), 1);
        QFile copy(copies()[0].filePath());
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("{\"format\": 1, \"fold"));

        // Nothing is saved over a file that can't be copied. A folder is one.
        QVERIFY(file.remove());
        QVERIFY(QDir().mkpath(file.fileName()));
        app.setFavorite(id, true);
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.list()->rowCount(), 1); // and it stays where it was
        QVERIFY(!app.list()->index(0).data(ProjectList::FavoriteRole).toBool());
    }

    void aMissingCopyIsSaid()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
            QVERIFY(app.notice().isEmpty());
        }
        QFile inTheWay(folder.filePath(QStringLiteral("my-data/copies")));
        QVERIFY(inTheWay.open(QIODevice::WriteOnly));
        AppModel app(folder.path());
        QVERIFY(app.notice().contains(QStringLiteral("safety copy")));
        QCOMPARE(app.projects().size(), 1);
    }

    void anEmptiedExampleIsFilledAgain()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        app.editData();
        while (app.tidy()->columns()->rowCount())
            app.takeOut(app.tidy()->columns()->index(0).data(ColumnsModel::KeyRole).toString());
        QVERIFY(!app.hasData());
        app.showProjects();
        app.openSample();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.projects().size(), 1);
        QCOMPARE(AppModel(folder.path()).projects().size(), 1);
    }

    // The files of versions from before My data.
    void earlierProjectsAreLeftAlone()
    {
        QTemporaryDir folder;
        QVERIFY(QDir(folder.path()).mkpath(QStringLiteral("projects")));
        QFile old(folder.filePath(QStringLiteral("projects/x.json")));
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write("{\"format\": 1, \"id\": \"x\"}");
        old.close();
        {
            AppModel app(folder.path());
            QCOMPARE(app.projects().size(), 0);
            QVERIFY(app.notice().contains(QStringLiteral("starts empty")));
        }
        QVERIFY(AppModel(folder.path()).notice().isEmpty()); // it is said once
        QVERIFY(old.open(QIODevice::ReadOnly));
        QCOMPARE(old.readAll(), QByteArray("{\"format\": 1, \"id\": \"x\"}"));
    }

    void failedSaveIsReported()
    {
        // A file where the folder should be, so that saving can't work.
        AppModel app(write("x", QStringLiteral("blocked")).toLocalFile());
        app.createProject(QStringLiteral("Mine"));
        QCOMPARE(app.page(), QStringLiteral("projects"));
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.projects().size(), 0);
    }
};

QTEST_GUILESS_MAIN(TestProjects)
#include "test_projects.moc"
