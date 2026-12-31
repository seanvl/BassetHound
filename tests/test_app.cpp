// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "convert.h"

#include <QTemporaryDir>
#include <QTest>

#include <cmath>

// Goes through the app's own steps, without the screens.
using namespace basset;

class TestApp : public QObject
{
    Q_OBJECT

    QTemporaryDir m_files;

    QUrl write(const QByteArray &text, const QString &name = QStringLiteral("test.csv"))
    {
        QFile file(m_files.filePath(name));
        if (file.open(QIODevice::WriteOnly))
            file.write(text);
        return QUrl::fromLocalFile(file.fileName());
    }
    static int rowNamed(ColumnsModel *columns, const QString &name)
    {
        for (int row = 0; row < columns->rowCount(); ++row) {
            if (columns->index(row).data(ColumnsModel::NameRole) == name)
                return row;
        }
        return -1;
    }

private slots:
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
            QCOMPARE(app.page(), QStringLiteral("chart"));
            QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        }
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 1);
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));

        // Later changes keep the records and are saved too.
        app.editData();
        app.columns()->setName(rowNamed(app.columns(), QStringLiteral("Sleep")), QStringLiteral("Rest"));
        for (const QVariant &choice : app.mainChoices()) {
            if (choice.toMap()[QStringLiteral("name")] == QStringLiteral("Rest"))
                app.setMainKey(choice.toMap()[QStringLiteral("key")].toString());
        }
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Rest"));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(2));

        // A second file gets names that are free, and the main measure stays.
        app.importFile(write("Date,Mood\n2026-02-01,7\n"));
        QCOMPARE(rowNamed(app.columns(), QStringLiteral("Mood 2")), 0);
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Rest"));

        app.deleteProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(AppModel(folder.path()).projects().size(), 0);
    }

    void deletesOneDataSet()
    {
        QTemporaryDir folder;
        const auto deleteNamed = [](AppModel &app, const QString &name) {
            const int row = rowNamed(app.columns(), name);
            app.deleteDataSet(app.columns()->index(row).data(ColumnsModel::KeyRole).toString());
        };
        const auto holds = [](const AppModel &app) {
            return app.projects()[0].toMap()[QStringLiteral("holds")].toString();
        };
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
            app.importFile(write("Date,Steps,Mood,Sleep\n2026-01-01,10,5,7\n2026-01-02,20,6,8\n"));
            deleteNamed(app, QStringLiteral("Steps")); // nothing is saved yet, so nothing happens
            QCOMPARE(app.columns()->rowCount(), 3);
            QVERIFY(app.finishTidy());

            // Deleting the main measure moves the chart to another one. What was typed
            // for the others stays, but is not saved yet.
            app.editData();
            app.columns()->setName(rowNamed(app.columns(), QStringLiteral("Sleep")), QStringLiteral("Rest"));
            deleteNamed(app, QStringLiteral("Mood"));
            QCOMPARE(app.page(), QStringLiteral("tidy"));
            QCOMPARE(app.measureName(), QStringLiteral("Steps"));
            QCOMPARE(app.columns()->rowCount(), 2);
            QCOMPARE(app.mainChoices().size(), 2);
            QCOMPARE(holds(app), QStringLiteral("Steps, Sleep"));
            QCOMPARE(holds(AppModel(folder.path())), QStringLiteral("Steps, Sleep"));

            // The changes still reach the right data set.
            QVERIFY(app.finishTidy());
            QCOMPARE(holds(app), QStringLiteral("Steps, Rest"));
            app.deleteDataSet(QStringLiteral("no such id"));
            QCOMPARE(holds(app), QStringLiteral("Steps, Rest"));

            app.editData();
            deleteNamed(app, QStringLiteral("Steps"));
            QCOMPARE(app.mainMeasure()->records[0].text, std::string("7"));
            deleteNamed(app, QStringLiteral("Rest"));
            QCOMPARE(app.page(), QStringLiteral("import"));
            QVERIFY(!app.hasData());
        }
        // The project is still there, empty, and its file holds none of the records.
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 1);
        QCOMPARE(holds(app), QString());
        for (const QFileInfo &info : QDir(folder.filePath(QStringLiteral("projects"))).entryInfoList(QDir::Files)) {
            QFile file(info.filePath());
            QVERIFY(file.open(QIODevice::ReadOnly));
            QVERIFY(!file.readAll().contains("records"));
        }
    }

    void anEmptiedExampleIsFilledAgain()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        app.editData();
        while (app.columns()->rowCount())
            app.deleteDataSet(app.columns()->index(0).data(ColumnsModel::KeyRole).toString());
        QVERIFY(!app.hasData());
        app.showProjects();
        app.openSample();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.projects().size(), 1);
        QCOMPARE(AppModel(folder.path()).projects().size(), 1);
    }

    void rejectsTheWholeFile()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood\n2026-01-01,5\n,secret\n2026-01-03,x,y\n"));
        QCOMPARE(app.page(), QStringLiteral("import"));
        QVERIFY(!app.hasData());
        QCOMPARE(app.problem()[QStringLiteral("first")].toString(), QStringLiteral("Line 3 has no date"));
        QCOMPARE(app.problem()[QStringLiteral("others")].toList().size(), 1);
        QVERIFY(!app.problem()[QStringLiteral("canAdjust")].toBool());

        // The log says where and why, and never holds what was in the file.
        QFile log(folder.filePath(QStringLiteral("import-log.txt")));
        QVERIFY(log.open(QIODevice::ReadOnly));
        const QByteArray text = log.readAll();
        QVERIFY(text.contains("test.csv"));
        QVERIFY(text.contains("Line 3 has no date"));
        QVERIFY(text.contains("Line 4 has too many columns"));
        QVERIFY(!text.contains("secret"));

        app.importFile(QUrl::fromLocalFile(QStringLiteral("/nowhere/gone.csv")));
        QVERIFY(app.problem()[QStringLiteral("title")].toString().contains(QStringLiteral("gone.csv")));
    }

    void aColumnCanBeReadAnotherWay()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Score\n2026-01-01,5,1\n2026-01-02,6,2\n2026-01-03,7,none\n"));
        QVERIFY(app.problem()[QStringLiteral("canAdjust")].toBool());
        app.adjustColumns();
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        QVERIFY(!app.finishTidy()); // the same problem as before
        app.closeProblem();
        app.columns()->setKind(rowNamed(app.columns(), QStringLiteral("Score")), int(Kind::Note));
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
    }

    void asksForCorrections()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Steps\n03/04/2026,5,10\n05/04/2026,6,20\n"));
        QCOMPARE(app.dateOrders().size(), 2);
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidyError().isEmpty());
        app.setDateOrder(int(DateOrder::DayFirst));
        QCOMPARE(app.tidyError(), QString());

        ColumnsModel *columns = app.columns();
        const auto errorAt = [&](int row, ColumnsModel::Role role) {
            return columns->index(row).data(role).toString();
        };
        columns->setName(1, QStringLiteral(" "));
        QVERIFY(!app.finishTidy());
        QVERIFY(!errorAt(1, ColumnsModel::NameErrorRole).isEmpty());
        columns->setName(1, QStringLiteral("mood"));
        QVERIFY(!app.finishTidy());
        QVERIFY(!errorAt(1, ColumnsModel::NameErrorRole).isEmpty());
        columns->setName(1, QStringLiteral("Walked"));

        for (const auto &[low, high] : QList<QPair<QString, QString>>{
                 {"", "10"}, {"10", "1"}, {"1", "5"}}) { // blank, backward, too short for a 6
            columns->setScale(0, low, high);
            QVERIFY(!errorAt(0, ColumnsModel::ScaleErrorRole).isEmpty());
            QVERIFY(!app.finishTidy());
        }
        columns->setScale(0, QStringLiteral("0"), QStringLiteral("10"));
        QVERIFY(app.finishTidy());
        QCOMPARE(toQt(app.mainMeasure()->records[0].when.day), QDate(2026, 4, 3));
        QCOMPARE(daily(app.mainMeasure()->records, app.mainMeasure()->reading).begin()->second, 0.0);
    }

    void leavingEverythingOutIsRefused()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood\n2026-01-01,5\n"));
        app.columns()->setLeftOut(0, true);
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidyError().isEmpty());
        app.cancelTidy();
        QCOMPARE(app.page(), QStringLiteral("import"));
        QVERIFY(!app.hasData());
    }

    void leavingOutCanBeUndone()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Steps\n2026-01-01,5,10\n2026-01-02,6,20\n"));
        ColumnsModel *columns = app.columns();
        const auto kind = [&] { return columns->index(1).data(ColumnsModel::KindRole).toInt(); };
        // It is a button, not one of the kinds.
        QVERIFY(!columns->index(1).data(ColumnsModel::KindsRole).toList().contains(int(Kind::LeaveOut)));
        columns->setKind(1, int(Kind::Category));
        columns->setLeftOut(1, true);
        QCOMPARE(kind(), int(Kind::LeaveOut));
        columns->setLeftOut(1, false);
        QCOMPARE(kind(), int(Kind::Category)); // as it was, not a new guess
        columns->setKind(1, int(Kind::Number));
        QVERIFY(app.finishTidy());

        // After saving, it is hidden and its records stay.
        app.editData();
        columns->setLeftOut(1, true);
        QVERIFY(app.finishTidy());
        app.editData();
        QCOMPARE(kind(), int(Kind::LeaveOut));
        columns->setLeftOut(1, false);
        QCOMPARE(kind(), int(Kind::Number));
    }

    void asksWhichDatesToUse()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));

        // With one date column there is nothing to choose, and no other column is
        // offered.
        app.importFile(write("Date,Mood\n2026-01-01,5\n"));
        QCOMPARE(app.dateColumns().size(), 1);
        QCOMPARE(app.dateColumn(), 0);

        // The blank in "Fixed" is no problem unless that column is chosen.
        app.importFile(write("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6,\n"));
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        QCOMPARE(app.dateColumns().size(), 2);
        QCOMPARE(app.dateColumn(), -1);
        QCOMPARE(app.dateText(), QString());
        // Each is shown by name with its first rows, next to the rest of those rows.
        const QVariantMap fixed = app.dateColumns()[1].toMap();
        QCOMPARE(fixed[QStringLiteral("name")].toString(), QStringLiteral("Fixed"));
        QCOMPARE(fixed[QStringLiteral("values")].toStringList(), QStringList({QStringLiteral("2026-02-01"), QString()}));
        QCOMPARE(fixed[QStringLiteral("blank")].toInt(), 1);
        QCOMPARE(app.otherColumns().size(), 1);
        QCOMPARE(app.otherColumns()[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Cost"));
        QCOMPARE(app.columns()->rowCount(), 1); // neither date column is data yet
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidyError().isEmpty());
        QVERIFY(!app.hasData());

        app.columns()->setName(0, QStringLiteral("Price"));
        app.setDateColumn(1);
        QCOMPARE(app.dateColumn(), 1);
        QCOMPARE(app.tidyError(), QString());
        QVERIFY(!app.finishTidy());
        QVERIFY(app.problem()[QStringLiteral("canAdjust")].toBool());
        app.adjustColumns();

        app.setDateColumn(0); // the app's own guess has to be confirmed too
        QCOMPARE(app.dateColumn(), 0);
        QCOMPARE(app.columns()->rowCount(), 2);
        QCOMPARE(rowNamed(app.columns(), QStringLiteral("Price")), 0);
        QVERIFY(app.finishTidy());
        QCOMPARE(toQt(app.mainMeasure()->records[0].when.day), QDate(2026, 1, 1));

        // A mistake that no choice can solve is still reported at once.
        app.cancelTidy();
        app.importFile(write("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6\n"));
        QVERIFY(!app.problem().isEmpty());
        QVERIFY(!app.problem()[QStringLiteral("canAdjust")].toBool());
    }

    void unreadableProjectsAreLeftAlone()
    {
        QTemporaryDir folder;
        QVERIFY(QDir(folder.path()).mkpath(QStringLiteral("projects")));
        QFile newer(folder.filePath(QStringLiteral("projects/x.json")));
        QVERIFY(newer.open(QIODevice::WriteOnly));
        newer.write("{\"format\": 99, \"id\": \"x\"}");
        newer.close();
        AppModel app(folder.path());
        QCOMPARE(app.projects().size(), 0);
        QVERIFY(!app.notice().isEmpty());
        QVERIFY(newer.exists());
    }

    void daylightIsOneLayer()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            app.createProject(QStringLiteral("Mine"));
            QByteArray text("Date,Mood\n");
            // Best in June and worst in December.
            for (QDate day(2025, 1, 1); day.year() == 2025; day = day.addDays(1)) {
                text += day.toString(Qt::ISODate).toUtf8() + ','
                    + QByteArray::number(4 + qRound(3 * std::cos((day.dayOfYear() - 172) / 58.1))) + '\n';
            }
            app.importFile(write(text));
            QVERIFY(app.finishTidy());
            QVERIFY(!app.showsDaylight());
            QVERIFY(app.daylightAnswer(0).isEmpty());

            QVERIFY(app.findCities(QStringLiteral("no such city")).isEmpty());
            app.chooseCity(0); // nothing was found, so nothing happens
            QVERIFY(!app.showsDaylight());
            const QVariantList found = app.findCities(QStringLiteral("paris"));
            QVERIFY(!found.isEmpty());
            QCOMPARE(found[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Paris, France"));
            app.chooseCity(0);
            QVERIFY(app.showsDaylight());

            const QVariantMap answer = app.daylightAnswer(0);
            QCOMPARE(answer[QStringLiteral("sentence")].toString(),
                     QStringLiteral("Longer days went with a better mood."));
            QCOMPARE(answer[QStringLiteral("groups")].toList().size(), 3);
            QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("365 days")));
            // A week is too short to say anything.
            QCOMPARE(app.daylightAnswer(7)[QStringLiteral("verdict")].toString(),
                     QStringLiteral("Not enough data"));
            QVERIFY(app.daylightAnswer(7)[QStringLiteral("groups")].toList().isEmpty());
        }
        AppModel app(folder.path());
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(app.showsDaylight());
        app.setShowsDaylight(false);
        QVERIFY(!app.showsDaylight());
        QCOMPARE(app.cityName(), QStringLiteral("Paris, France")); // for next time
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

QTEST_GUILESS_MAIN(TestApp)
#include "test_app.moc"
