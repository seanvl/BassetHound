// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "convert.h"

#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <algorithm>
#include <cmath>

// Goes through the app's own steps, without the screens.
using namespace basset;

// Stands in for NASA. It gives every day a figure except those from `missingFrom`.
class FakeNasa : public QObject
{
public:
    FakeNasa()
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                m_request += socket->readAll();
                if (!m_request.contains("\r\n\r\n"))
                    return;
                requests.append(QString::fromLatin1(m_request));
                m_request.clear();
                const QByteArray body = text.isEmpty() ? weather(requests.last()) : text;
                socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: "
                              + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
    }
    QUrl address() const { return QUrl(QStringLiteral("http://127.0.0.1:%1/daily").arg(m_server.serverPort())); }
    static QDate dateIn(const QString &request, const QString &name)
    {
        return QDate::fromString(request.section(name + u'=', 1).left(8), QStringLiteral("yyyyMMdd"));
    }

    QByteArray status = "200 OK";
    QByteArray text; // instead of weather
    QDate missingFrom;
    double warmth = 10;
    QStringList requests;

private:
    QByteArray weather(const QString &request) const
    {
        QByteArray days;
        const QDate last = dateIn(request, QStringLiteral("end"));
        for (QDate day = dateIn(request, QStringLiteral("start")); day <= last; day = day.addDays(1)) {
            // Warm in June and cold in December.
            const double value = missingFrom.isValid() && day >= missingFrom
                ? -999 : warmth + 10 * std::cos((day.dayOfYear() - 172) / 58.1);
            days += (days.isEmpty() ? "\"" : ",\"") + day.toString(QStringLiteral("yyyyMMdd")).toLatin1() + "\":"
                + QByteArray::number(value);
        }
        return "{\"properties\":{\"parameter\":{\"T2M\":{" + days
            + "}}},\"header\":{\"api\":{\"version\":\"v9\"},\"fill_value\":-999.0}}";
    }

    QTcpServer m_server;
    QByteArray m_request;
};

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

    static bool shows(const AppModel &app, Layer layer)
    {
        const auto layers = app.shownLayers();
        return std::find(layers.begin(), layers.end(), layer) != layers.end();
    }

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

        // A second file kept separate gets names that are free, and the main measure
        // stays.
        app.importFile(write("Date,Mood\n2026-02-01,7\n"));
        QCOMPARE(rowNamed(app.columns(), QStringLiteral("Mood 2")), 0);
        app.columns()->setJoin(0, int(Join::Separate));
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Rest"));

        app.deleteProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(AppModel(folder.path()).projects().size(), 0);
    }

    void sameDataIsNotAddedTwice()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        const QByteArray file("Date,Noise,Note\n2026-01-01,40,a\n2026-01-02,50,b\n2026-01-03,45,b\n");
        const auto holds = [&app] {
            return app.projects()[0].toMap()[QStringLiteral("holds")].toString();
        };
        const auto join = [&app](int row) {
            return app.columns()->index(row).data(ColumnsModel::JoinRole).toInt();
        };
        const auto records = [&app] { return app.mainMeasure()->records.size(); };
        app.importFile(write(file));
        QVERIFY(!app.nothingNew());
        app.columns()->setName(0, QStringLiteral("Loudness"));
        QVERIFY(app.finishTidy());

        // The file's name and the new name of the data set make no difference.
        app.importFile(write(file, QStringLiteral("other.csv")));
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        QVERIFY(app.nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(holds(), QStringLiteral("Loudness, Note"));
        QCOMPARE(records(), size_t(3));

        // Unless the user wants a copy.
        app.importFile(write(file));
        app.columns()->setJoin(0, int(Join::Separate));
        QVERIFY(!app.nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(), QStringLiteral("Loudness, Note, Noise"));
        app.editData();
        app.deleteDataSet(app.columns()->index(2).data(ColumnsModel::KeyRole).toString());

        // More records go into the data sets that are there.
        app.importFile(write(file + "2026-01-04,60,c\n"));
        QCOMPARE(join(0), int(Join::KeepOld));
        QVERIFY(!app.nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(), QStringLiteral("Loudness, Note"));
        QCOMPARE(records(), size_t(4));

        // Values that differ are asked about, and nothing is saved until then.
        app.importFile(write("Date,Noise\n2026-01-03,45\n2026-01-04,61\n2026-01-05,30\n"));
        QCOMPARE(join(0), int(Join::Ask));
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidyError().isEmpty());
        QCOMPARE(records(), size_t(4));
        // Leaving it out is an answer too.
        app.columns()->setLeftOut(0, true);
        QVERIFY(!app.finishTidy());
        QCOMPARE(app.tidyError(), QStringLiteral("Everything is left out. Choose something else for at least one column."));
        app.columns()->setLeftOut(0, false);
        QCOMPARE(join(0), int(Join::Ask));
        app.columns()->setJoin(0, int(Join::UseNew));
        QVERIFY(app.finishTidy());
        QCOMPARE(records(), size_t(5));
        QCOMPARE(app.mainMeasure()->records[3].text, std::string("61"));

        // It is saved, and dates that have to be asked about are compared afterwards.
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(again.mainMeasure()->records.size(), size_t(5));
        again.importFile(write("Date,Noise\n01/02/2026,50\n01/03/2026,45\n"));
        QVERIFY(!again.nothingNew());
        again.setDateOrder(int(DateOrder::MonthFirst));
        QVERIFY(again.nothingNew());
        again.setDateOrder(int(DateOrder::DayFirst));
        QVERIFY(!again.nothingNew());

        // The same goes for a file with two date columns.
        again.importFile(write("Date,Noise,Sent\n2026-01-02,50,2026-03-01\n2026-01-03,45,2026-03-02\n"));
        again.columns()->setLeftOut(0, false);
        QVERIFY(!again.nothingNew());
        again.setDateColumn(0);
        QCOMPARE(again.columns()->index(0).data(ColumnsModel::JoinRole).toInt(), int(Join::KeepOld));
    }

    // Changing a project keeps what a newer version of the app saved in it.
    void keepsWhatNewerAppsSave()
    {
        QTemporaryDir folder;
        QVERIFY(QDir(folder.path()).mkpath(QStringLiteral("projects")));
        const QString path = folder.filePath(QStringLiteral("projects/p.json"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"format":1,"id":"p","name":"Newer","main":"d","created":"","dataSets":[)"
                   R"({"id":"d","name":"Mood","kind":"mood","combine":"average","recipe":"How I felt",)"
                   R"("records":[["2026-01-01","5"]]}],"city":{"name":"Oslo","latitude":59.5,"longitude":10.5},)"
                   R"("layers":["moonlight"],"description":"Mine","goal":"Rest"})");
        file.close();

        AppModel app(folder.path());
        app.openProject(QStringLiteral("p"));
        app.addLayer(QStringLiteral("daylight"));
        app.editData();
        app.columns()->setName(0, QStringLiteral("Feeling"));
        QVERIFY(app.finishTidy());
        app.importFile(write("Date,Sleep\n2026-01-01,7\n"));
        QVERIFY(app.finishTidy());

        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray saved = file.readAll();
        for (const char *kept : {R"("name":"Feeling")", R"("name":"Sleep")", R"("recipe":"How I felt")",
                                 R"("layers":["moonlight","daylight"])", R"("description":"Mine")", R"("goal":"Rest")"})
            QVERIFY2(saved.contains(kept), kept);
        file.close();

        // The same goes for the example, when it is opened again after its data was deleted.
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"format":1,"id":"p","name":"Made-up example","dataSets":[],"layers":["moonlight"],)"
                   R"("description":"Mine","goal":"Rest"})");
        file.close();
        AppModel again(folder.path());
        again.openSample();
        QCOMPARE(again.page(), QStringLiteral("chart"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray example = file.readAll();
        for (const char *kept : {R"("layers":["moonlight"])", R"("description":"Mine")", R"("goal":"Rest")", R"("records")"})
            QVERIFY2(example.contains(kept), kept);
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

    void deletingKeepsDaylight()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.openSample();
        app.addLayer(QStringLiteral("daylight"));
        const auto sentence = [](const AppModel &model) {
            return model.layerAnswer(QStringLiteral("daylight"), 0)[QStringLiteral("sentence")].toString();
        };
        QVERIFY(sentence(app).contains(QStringLiteral("mood")));

        // The answer moves to the measure that takes over.
        app.editData();
        const int mood = rowNamed(app.columns(), QStringLiteral("Mood"));
        app.deleteDataSet(app.columns()->index(mood).data(ColumnsModel::KeyRole).toString());
        QVERIFY(shows(app, Layer::Daylight));
        QVERIFY(app.measureName() != QStringLiteral("Mood"));
        QVERIFY(!sentence(app).isEmpty());
        QVERIFY(!sentence(app).contains(QStringLiteral("mood")));

        // With nothing left there is no answer, and the city stays for the next file.
        while (app.columns()->rowCount())
            app.deleteDataSet(app.columns()->index(0).data(ColumnsModel::KeyRole).toString());
        QVERIFY(app.layerAnswer(QStringLiteral("daylight"), 0).isEmpty());
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(again.cityName(), QStringLiteral("Oslo, Norway"));
        again.importFile(write("Date,Mood\n2026-02-01,7\n"));
        QVERIFY(again.finishTidy());
        QCOMPARE(again.layerAnswer(QStringLiteral("daylight"), 0)[QStringLiteral("verdict")].toString(),
                 QStringLiteral("Not enough data"));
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
            QCOMPARE(rows(app), QStringLiteral("Health, .Sleep, ..Naps, .Gold"));
            list->setOpen(sleep, false);
        }
        AppModel app(folder.path());
        QCOMPARE(rows(app), QStringLiteral("Health, .Sleep, .Gold"));
        QVERIFY(app.list()->index(2).data(ProjectList::FavoriteRole).toBool());

        // Deleting a folder never deletes a project.
        app.deleteFolder(idOf(app, QStringLiteral("Health")));
        QCOMPARE(rows(app), QStringLiteral("Sleep, Gold"));
        app.deleteFolder(idOf(app, QStringLiteral("Sleep")));
        QCOMPARE(app.projects().size(), 2);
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
        // Made-up projects in folders, as an older app and this one save them.
        QTemporaryDir folder;
        QVERIFY(QDir(folder.path()).mkpath(QStringLiteral("projects")));
        const QDateTime today = QDateTime::currentDateTimeUtc();
        const auto add = [&](const QString &name, int daysAgo) {
            QFile file(folder.filePath(QStringLiteral("projects/%1.json").arg(name)));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QStringLiteral("{\"format\":1,\"id\":\"%1\",\"name\":\"%1\",\"created\":\"%2\"}")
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
        list->setOnlyFavorites(true);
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
        QFile file(folder.filePath(QStringLiteral("library.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"format\": 1, \"fold");
        file.close();
        AppModel app(folder.path());
        QVERIFY(!app.notice().isEmpty());
        QCOMPARE(app.list()->rowCount(), 1);

        // The first change keeps a copy of the file, and the next ones have no need to.
        const auto copies = [&] {
            return QDir(folder.path()).entryInfoList({QStringLiteral("library-*.json")});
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
        QVERIFY(!app.list()->index(0).data(ProjectList::FavoriteRole).toBool());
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
            QVERIFY(!shows(app, Layer::Daylight));
            QVERIFY(app.layerAnswer(QStringLiteral("daylight"), 0).isEmpty());

            QVERIFY(app.findCities(QStringLiteral("no such city")).isEmpty());
            app.chooseCity(0); // nothing was found, so nothing happens
            QVERIFY(!shows(app, Layer::Daylight));
            const QVariantList found = app.findCities(QStringLiteral("paris"));
            QVERIFY(!found.isEmpty());
            QCOMPARE(found[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Paris, France"));
            app.chooseCity(0);
            app.addLayer(QStringLiteral("daylight"));
            QVERIFY(shows(app, Layer::Daylight));

            const QVariantMap answer = app.layerAnswer(QStringLiteral("daylight"), 0);
            QCOMPARE(answer[QStringLiteral("sentence")].toString(),
                     QStringLiteral("Longer days went with a better mood."));
            QCOMPARE(answer[QStringLiteral("groups")].toList().size(), 3);
            QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("365 days")));
            // A week is too short to say anything.
            QCOMPARE(app.layerAnswer(QStringLiteral("daylight"), 7)[QStringLiteral("verdict")].toString(),
                     QStringLiteral("Not enough data"));
            QVERIFY(app.layerAnswer(QStringLiteral("daylight"), 7)[QStringLiteral("groups")].toList().isEmpty());
        }
        AppModel app(folder.path());
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(shows(app, Layer::Daylight));
        app.removeLayer(QStringLiteral("daylight"));
        QVERIFY(!shows(app, Layer::Daylight));
        QCOMPARE(app.cityName(), QStringLiteral("Paris, France")); // for next time
    }

    void weatherIsLookedUpWithTheUsersAgreement()
    {
        FakeNasa nasa;
        QTemporaryDir folder;
        const QString temperature = QStringLiteral("temperature");
        const auto sentence = [&](const AppModel &app) {
            return app.layerAnswer(temperature, 0)[QStringLiteral("sentence")].toString();
        };
        {
            AppModel app(folder.path());
            app.setWeatherAddress(nasa.address());
            app.createProject(QStringLiteral("Mine"));
            QByteArray text("Date,Mood\n");
            for (QDate day(2025, 1, 1); day.year() == 2025; day = day.addDays(1)) {
                text += day.toString(Qt::ISODate).toUtf8() + ','
                    + QByteArray::number(4 + qRound(3 * std::cos((day.dayOfYear() - 172) / 58.1))) + '\n';
            }
            app.importFile(write(text));
            QVERIFY(app.finishTidy());

            // Nothing is asked before there is a city and a yes.
            app.addLayer(temperature);
            app.findCities(QStringLiteral("oslo"));
            app.chooseCity(0);
            app.addLayer(temperature);
            app.addLayer(QStringLiteral("no such layer"));
            QVERIFY(app.shownLayers().empty());
            app.addLayer(QStringLiteral("daylight"));
            app.allowWeather();
            QVERIFY(!app.weatherLoading());
            app.addLayer(temperature);
            QVERIFY(app.weatherLoading());
            QVERIFY(app.layerAnswer(temperature, 0).isEmpty());
            QTRY_VERIFY(!app.weatherLoading());
            QCOMPARE(app.weatherError(), QString());
            QCOMPARE(sentence(app), QStringLiteral("Warmer days went with a better mood."));
            const QVariantMap answer = app.layerAnswer(temperature, 0);
            QVERIFY(answer[QStringLiteral("credit")].toString().contains(QStringLiteral("NASA")));
            QVERIFY(answer[QStringLiteral("how")].toString().contains(QStringLiteral("Daily v9")));

            // Only a rough place and the dates are sent.
            QCOMPARE(nasa.requests.size(), 1);
            const QString &request = nasa.requests[0];
            QVERIFY(request.startsWith(QStringLiteral("GET /daily?parameters=T2M,PRECTOTCORR,SNODP,CLOUD_AMT,PS"
                "&latitude=59.9&longitude=10.8&community=AG&start=20250101&end=20251231&format=JSON"
                "&time-standard=LST HTTP/1.1")));
            QVERIFY(!request.contains(QStringLiteral("Mine")));
            QVERIFY(!request.contains(QStringLiteral("Mood")));

            // More of the same weather needs no second question.
            app.addLayer(QStringLiteral("rain"));
            QVERIFY(!app.weatherLoading());
        }
        AppModel app(folder.path());
        app.setWeatherAddress(nasa.address());
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(!app.weatherLoading()); // saved, and final by now
        QCOMPARE(sentence(app), QStringLiteral("Warmer days went with a better mood."));

        // Another city has other weather, and the old one is not used for it.
        app.findCities(QStringLiteral("sydney"));
        app.chooseCity(0);
        QVERIFY(app.weatherLoading());
        QVERIFY(app.layerAnswer(temperature, 0).isEmpty());
        QTRY_COMPARE(nasa.requests.size(), 2);
        QTRY_VERIFY(!sentence(app).isEmpty());

        // The first city's weather was not thrown away.
        app.findCities(QStringLiteral("oslo"));
        app.chooseCity(0);
        QVERIFY(!app.weatherLoading());
        QVERIFY(!sentence(app).isEmpty());
        QCOMPARE(nasa.requests.size(), 2);

        // Without weather on the chart, nothing is asked.
        app.removeLayer(temperature);
        app.removeLayer(QStringLiteral("rain"));
        app.findCities(QStringLiteral("paris"));
        app.chooseCity(0);
        QVERIFY(!app.weatherLoading());

        // An answer for a project that was deleted meanwhile goes nowhere.
        app.addLayer(temperature);
        QVERIFY(app.weatherLoading());
        app.deleteProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        QVERIFY(!app.weatherLoading());
    }

    void lateWeatherIsFilledIn()
    {
        FakeNasa nasa;
        QTemporaryDir folder;
        const QDate today = toQt(AppModel::today());
        nasa.missingFrom = today.addDays(-3);
        const auto count = [&](const AppModel &app) {
            return int(app.layerValues(Layer::Temperature, Day(0), AppModel::today()).size());
        };
        QString id;
        {
            AppModel app(folder.path());
            app.setWeatherAddress(nasa.address());
            app.createProject(QStringLiteral("Mine"));
            QByteArray text("Date,Mood\n");
            for (int i = 39; i >= 0; --i)
                text += today.addDays(-i).toString(Qt::ISODate).toUtf8() + ',' + QByteArray::number(1 + i % 7) + '\n';
            app.importFile(write(text));
            QVERIFY(app.finishTidy());
            app.findCities(QStringLiteral("oslo"));
            app.chooseCity(0);
            app.allowWeather();
            app.addLayer(QStringLiteral("temperature"));
            QTRY_COMPARE(count(app), 36);
            QVERIFY(app.layerAnswer(QStringLiteral("temperature"), 0)[QStringLiteral("how")].toString()
                        .contains(QStringLiteral("4 days with a record but no weather")));
            id = app.projects()[0].toMap()[QStringLiteral("id")].toString();
            app.openProject(id);
            QVERIFY(!app.weatherLoading()); // at most once a day
        }
        // As if the weather was looked up yesterday.
        QFile file(folder.filePath(QStringLiteral("projects/%1.json").arg(id)));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QByteArray saved = file.readAll();
        file.close();
        const auto asked = [](QDate date) { return "\"asked\":\"" + date.toString(Qt::ISODate).toUtf8() + '"'; };
        QVERIFY(saved.contains(asked(today)));
        saved.replace(asked(today), asked(today.addDays(-1)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(saved);
        file.close();

        nasa.missingFrom = {};
        nasa.warmth = 12; // the first figures are improved too
        AppModel app(folder.path());
        app.setWeatherAddress(nasa.address());
        app.openProject(id);
        QCOMPARE(count(app), 36); // still there while it looks
        QTRY_COMPARE(count(app), 40);
        QCOMPARE(nasa.requests.size(), 2);
        const DailyValues values = app.layerValues(Layer::Temperature, Day(0), AppModel::today());
        QVERIFY(std::abs(values.begin()->second
                         - (12 + 10 * std::cos((today.addDays(-39).dayOfYear() - 172) / 58.1))) < 0.01);
    }

    void failedLookupsAreExplained()
    {
        FakeNasa nasa;
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setWeatherAddress(nasa.address());
        app.openSample();
        app.allowWeather();
        nasa.status = "503 Busy";
        nasa.text = "<html>";
        app.addLayer(QStringLiteral("temperature"));
        QTRY_VERIFY(app.weatherError().contains(QStringLiteral("503")));
        QVERIFY(app.layerAnswer(QStringLiteral("temperature"), 0).isEmpty());
        QVERIFY(app.problem().isEmpty()); // it is not a reason to interrupt
        nasa.status = "429 Slow down";
        app.lookUpWeather();
        QCOMPARE(app.weatherError(), QString());
        QTRY_VERIFY(app.weatherError().contains(QStringLiteral("few minutes")));
        nasa.status = "200 OK";
        app.lookUpWeather();
        QTRY_VERIFY(app.weatherError().contains(QStringLiteral("could not be read")));
        app.setWeatherAddress(QUrl(QStringLiteral("http://127.0.0.1:1/")));
        app.lookUpWeather();
        QTRY_VERIFY(app.weatherError().contains(QStringLiteral("internet connection")));
        // Trying again works once NASA does.
        nasa.text.clear();
        app.setWeatherAddress(nasa.address());
        app.lookUpWeather();
        QTRY_VERIFY(!app.layerAnswer(QStringLiteral("temperature"), 0).isEmpty());
        QCOMPARE(app.weatherError(), QString());
    }

    void unitsFollowTheCountry()
    {
        const QLocale before;
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QCOMPARE(AppModel::layerText(Layer::Temperature, 41), QStringLiteral("41 \u00b0F"));
        QLocale::setDefault(QLocale(QLocale::NorwegianBokmal, QLocale::Norway));
        QCOMPARE(AppModel::layerText(Layer::Temperature, 5), QStringLiteral("5,0 \u00b0C"));
        QLocale::setDefault(before);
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
