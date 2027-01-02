// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Importing a file and tidying it up.

#include "convert.h"
#include "helpers.h"
#include "medication.h"

#include <QTest>

using namespace basset;

class TestImport : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // The same units and dates on every computer.
        QLocale::setDefault(QLocale::c());
    }

    void healthIsImported()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds asked) override { kinds = asked; }
            Kinds kinds;
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        QVERIFY(!app.hasHealth());
        auto made = std::make_unique<MadeUp>();
        MadeUp *health = made.get();
        app.setHealth(std::move(made));
        QVERIFY(app.hasHealth());
        app.createProject(QStringLiteral("Mine"));

        HealthRecords records;
        records.today = Day(20003);
        for (int day = 20000; day < 20003; ++day) {
            records.moods.push_back({{day * 86'400'000LL + 1000, 0}, 0.5, true});
            records.steps.push_back({Day(day), 1000.0 + day});
            records.stepHours.push_back({{day * 86'400'000LL, 0}, 1000.0 + day});
        }
        const auto hours = [&folder]() -> std::vector<Piece> {
            Store::Problem problem;
            const auto store = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
            const auto all = store->allData().value_or(std::vector<StoredData>());
            for (const StoredData &data : all) {
                if (data.name == "Steps")
                    return store->pieces(data.id).value_or(std::vector<Piece>());
            }
            return {};
        };
        app.importHealth(true, false, true);
        QVERIFY(health->kinds.mood && !health->kinds.sleep && health->kinds.steps);
        QVERIFY(app.healthLoading());
        emit health->finished(records, {});
        QVERIFY(!app.healthLoading());
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        // In words that say what it is, and happy or not at first.
        const auto about = [&app](int row) {
            return app.tidy()->columns()->index(row).data(ColumnsModel::AboutRole).toString();
        };
        QCOMPARE(about(0), QStringLiteral("3 entries from Oct 4, 2024 to Oct 6, 2024. The chart shows one mood for each day: "
                                          "the average of your daily and momentary moods."));
        QCOMPARE(about(1), QStringLiteral("Total steps each day: 21000 to 21002, from Oct 4, 2024 to Oct 6, 2024."));
        QVERIFY(hours().empty()); // not before the import is saved
        QVERIFY(app.finishTidy());
        QCOMPARE(hours().size(), size_t(3));
        QCOMPARE(hours()[0].value, std::string("21000"));
        app.finishChoosing();
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        QVERIFY(app.mainMeasure()->reading.asYesNo && app.asYesNo());
        QVERIFY(app.measureReading().kind == Kind::Mood); // over time it keeps its own scale
        QVERIFY(app.mainMeasure()->reading.isAboutMood());
        QCOMPARE(app.mainMeasure()->records[0].text, std::string("0.5"));
        QCOMPARE(app.mainMeasure()->source, std::string("Apple Health"));

        // Reading it again adds only what is new.
        records.today = Day(20004);
        records.moods.push_back({{20003 * 86'400'000LL, 0}, -0.25, true});
        app.showImport();
        app.importHealth(true, false, true);
        emit health->finished(records, {});
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        QCOMPARE(app.projects()[0].toMap()[QStringLiteral("holds")].toString(), QStringLiteral("Mood, Steps"));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(4));

        // A check keeps the smaller pieces too, also when the figures are the same.
        records.stepHours.push_back({{20000 * 86'400'000LL + 3'600'000, 0}, 5});
        app.checkHealth();
        emit health->finished(records, {});
        QVERIFY(app.check()->nothingNew());
        QCOMPARE(hours().size(), size_t(4));

        // Nothing to read and a refusal are explained, and change nothing.
        app.showImport();
        for (const QString &error : {QString(), QStringLiteral("Locked")}) {
            app.closeProblem();
            app.importHealth(true, true, true);
            emit health->finished({}, error);
            QVERIFY(!app.problem().isEmpty());
            QCOMPARE(app.page(), QStringLiteral("import"));
        }
        // An answer that comes after the user left is not shown.
        app.importHealth(true, true, true);
        app.showChart();
        emit health->finished(records, {});
        QCOMPARE(app.page(), QStringLiteral("chart"));
    }

    // Medications first, and the rest later.
    void healthIsReadInTwoParts()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds) override {}
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        auto made = std::make_unique<MadeUp>();
        MadeUp *health = made.get();
        app.setHealth(std::move(made));
        app.createProject(QStringLiteral("Mine"));
        HealthRecords doses;
        HealthRecords all;
        doses.today = all.today = Day(20010);
        for (int day = 20000; day < 20010; ++day) {
            doses.doses.push_back({{day * 86'400'000LL + 1000, 0}, "Example 20 MG Oral Tablet"});
            all.moods.push_back({{day * 86'400'000LL + 2000, 0}, 0.1 * (day % 10), true});
        }
        all.doses = doses.doses;
        app.importHealth(false, false, false, true);
        emit health->finished(doses, {});
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        app.showImport();
        app.importHealth(true, true, true, true);
        emit health->finished(all, {});
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        const QString holds = app.projects()[0].toMap()[QStringLiteral("holds")].toString();
        QCOMPARE(holds.count(QStringLiteral("Example")), 1); // not there twice
        QVERIFY(holds.contains(QStringLiteral("Mood")));
    }

#ifdef Q_OS_LINUX
    void aFileThatCantBeReadIsSaid()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        // It opens, and then reading it fails.
        app.importFile(QUrl::fromLocalFile(QStringLiteral("/proc/self/mem")));
        QVERIFY(app.problem()[QStringLiteral("first")].toString().contains(QStringLiteral("could not read all")));
    }
#endif

    void healthIsChecked()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds asked) override { kinds = asked; }
            Kinds kinds;
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        auto made = std::make_unique<MadeUp>();
        MadeUp *health = made.get();
        app.setHealth(std::move(made));
        app.createProject(QStringLiteral("Mine"));
        app.checkHealth();
        QVERIFY(!app.healthLoading()); // nothing from there yet

        HealthRecords records;
        records.today = Day(20010);
        for (int day = 20000; day < 20003; ++day)
            records.moods.push_back({{day * 86'400'000LL + 1000, 0}, 0.5, false});
        app.importHealth(true, false, false);
        emit health->finished(records, {});
        QVERIFY(app.finishTidy());
        app.finishChoosing();

        app.checkHealth();
        QVERIFY(health->kinds.mood && !health->kinds.sleep && !health->kinds.steps && !health->kinds.medications);
        emit health->finished(records, {});
        QCOMPARE(app.page(), QStringLiteral("check"));
        QVERIFY(app.check()->nothingNew());

        records.moods[1].value = -0.5;
        records.moods.push_back({{20004 * 86'400'000LL, 0}, 0.1, false});
        app.showChart();
        app.checkHealth();
        emit health->finished(records, {});
        QCOMPARE(app.check()->text(), QStringLiteral("This will be added:\nMood: 1 entry"));
        QCOMPARE(app.check()->unanswered(), 1);
        const QVariantMap question = app.check()->questions()[0].toMap();
        QCOMPARE(question[QStringLiteral("yes")].toString(), QStringLiteral("Use Unpleasant"));
        app.check()->answer(0, true);
        QCOMPARE(app.check()->unanswered(), 0);
        app.finishCheck();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(4));
        QCOMPARE(app.mainMeasure()->records[1].text, std::string("-0.5"));

        // A refusal is explained, and changes nothing.
        app.checkHealth();
        emit health->finished({}, {});
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(4));
    }

    // When doses were due, and what is archived, is kept without a question, in every project.
    void healthSaysWhenDosesWereDue()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds) override {}
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        auto made = std::make_unique<MadeUp>();
        MadeUp *health = made.get();
        app.setHealth(std::move(made));
        app.createProject(QStringLiteral("Mine"));
        // As it is in the file, so this is also what is there after a restart.
        const auto set = [&folder] { return ProjectStore(folder.path()).projects()[0].dataSets[0]; };
        const auto plan = [&set] { return set().reading.medication.plan; };
        const auto at = [](int day) { return HealthRecords::Moment{day * 86'400'000LL + 1000, 0}; };
        const std::string name = "Example 20 MG Oral Tablet";

        // As an earlier version read them: nothing about when they were due.
        HealthRecords records;
        records.today = Day(20050);
        for (const int day : {20000, 20014, 20031})
            records.doses.push_back({at(day), name});
        records.plansKnown = false;
        app.importHealth(false, false, false, true);
        emit health->finished(records, {});
        QVERIFY(app.problem()[QStringLiteral("title")].toString().contains(QStringLiteral("when doses were due")));
        app.closeProblem();
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        QVERIFY(plan() == DosePlan());
        QCOMPARE(set().records.size(), size_t(3));

        // Now Health says it. There is nothing new to add, and still it is saved.
        records.plansKnown = true;
        records.medications = {{name, true}};
        const int due[] = {20000, 20014, 20028};
        for (size_t i = 0; i < records.doses.size(); ++i)
            records.doses[i].due = at(due[i]);
        records.planned = {{at(20042), name}};
        const DosePlan known{{Day(20000), Day(20014), Day(20028), Day(20042)}, false, true};
        app.showChart();
        app.checkHealth();
        emit health->finished(records, {});
        QCOMPARE(app.page(), QStringLiteral("check"));
        QVERIFY(app.check()->nothingNew());
        QVERIFY(app.problem().isEmpty());
        QVERIFY(plan() == known);
        const DataSet saved = set();
        QCOMPARE(courseOf(saved.records, saved.reading).nextDue(Day(20031)).number(), 20042);

        // Without an answer, or when Health can't be read at all, everything stays.
        records.doses[1].due.reset();
        records.plansKnown = false;
        app.showChart();
        app.checkHealth();
        emit health->finished(records, {});
        QVERIFY(!app.problem().isEmpty());
        QVERIFY(plan() == known);
        app.closeProblem();
        app.showChart();
        app.checkHealth();
        emit health->finished({}, QStringLiteral("No answer"));
        QVERIFY(plan() == known);

        // Importing the same medication again brings it up to date too.
        app.closeProblem();
        records.plansKnown = true;
        records.medications[0].archived = false;
        app.showImport();
        app.importHealth(false, false, false, true);
        emit health->finished(records, {});
        QVERIFY(app.finishTidy());
        QVERIFY(!plan().archived);
        QCOMPARE(ProjectStore(folder.path()).projects()[0].dataSets.size(), size_t(1));
    }

    // A project with a recipe of its own works out its days from the same data in another way.
    void projectsHaveTheirOwnRecipe()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds) override {}
        };
        QTemporaryDir folder;
        HealthRecords records;
        records.today = Day(20003);
        const auto at = [](int day, int hour) { return HealthRecords::Moment{(day * 24LL + hour) * 3'600'000, 0}; };
        records.sleep = {{at(20000, 19), at(20001, 3)}, {at(20001, 23), at(20002, 6)}}; // 8 and 7 hours
        const auto days = [](const DataSet &set) {
            QString text;
            for (const Record &record : set.shown())
                text += QStringLiteral("%1=%2 ").arg(record.when.day.number() - 20000).arg(toQt(record.text));
            return text;
        };
        const auto idOf = [](const AppModel &app, const QString &name) {
            for (const QVariant &project : app.projects()) {
                if (project.toMap()[QStringLiteral("name")].toString() == name)
                    return project.toMap()[QStringLiteral("id")].toString();
            }
            return QString();
        };
        QFile file(QStringLiteral(":/recipes/apple-health.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray builtIn = file.readAll();
        QByteArray own = builtIn;
        own.replace("\"18:00\"", "\"20:00\"");
        QString first;
        QString second;
        {
            AppModel app(folder.path());
            auto made = std::make_unique<MadeUp>();
            MadeUp *health = made.get();
            app.setHealth(std::move(made));
            app.createProject(QStringLiteral("First"));
            first = idOf(app, QStringLiteral("First"));
            app.importHealth(false, true, false);
            emit health->finished(records, {});
            QVERIFY(app.finishTidy());
            app.finishChoosing();
            const QString id = toQt(app.mainMeasure()->id);
            app.createProject(QStringLiteral("Second"));
            second = idOf(app, QStringLiteral("Second"));
            QCOMPARE(app.useData({id}), QString());

            // A recipe with a mistake changes nothing.
            QByteArray wrong = builtIn;
            wrong.replace("\"18:00\"", "\"late\"");
            QCOMPARE(app.useRecipe(wrong).size(), 1);
            QCOMPARE(days(*app.mainMeasure()), QStringLiteral("1=8 2=7 "));
            QVERIFY(app.useRecipe(own).isEmpty());
            QCOMPARE(days(*app.mainMeasure()), QStringLiteral("0=8 2=7 "));
            QCOMPARE(app.mainMeasure()->records.size(), size_t(2)); // what is saved is the same
            QCOMPARE(app.mainMeasure()->records[0].when.day, Day(20001));

            // A new night is in both, and there is nothing to ask.
            records.today = Day(20004);
            records.sleep.push_back({at(20002, 19), at(20003, 1)});
            app.checkHealth();
            emit health->finished(records, {});
            QCOMPARE(app.check()->unanswered(), 0);
            app.finishCheck();
            QCOMPARE(days(*app.mainMeasure()), QStringLiteral("0=8 2=13 "));
            app.openProject(first);
            QCOMPARE(days(*app.mainMeasure()), QStringLiteral("1=8 2=7 3=6 "));
        }
        AppModel app(folder.path());
        app.openProject(second);
        QCOMPARE(days(*app.mainMeasure()), QStringLiteral("0=8 2=13 "));
        QVERIFY(app.useRecipe(builtIn).isEmpty());
        QCOMPARE(days(*app.mainMeasure()), QStringLiteral("1=8 2=7 3=6 "));
    }

    // Doses come in as one medication, and skipped ones say so.
    void healthDosesAreImported()
    {
        struct MadeUp : HealthReader
        {
            void start(Kinds asked) override { kinds = asked; }
            Kinds kinds;
        };
        QTemporaryDir folder;
        AppModel app(folder.path());
        auto made = std::make_unique<MadeUp>();
        MadeUp *health = made.get();
        app.setHealth(std::move(made));
        app.createProject(QStringLiteral("Mine"));
        HealthRecords records;
        records.today = Day(20010);
        for (int day = 20000; day < 20010; ++day) {
            const HealthRecords::Moment when{day * 86'400'000LL + 1000, 0};
            records.moods.push_back({when, 0.5, true});
            records.doses.push_back({when, day < 20005 ? "Example 10 mg Oral Tablet" : "Example 20 mg Oral Tablet",
                                     1, day == 20003});
        }
        app.importHealth(true, false, false, true);
        QVERIFY(health->kinds.medications);
        emit health->finished(records, {});
        ColumnsModel *columns = app.tidy()->columns();
        QCOMPARE(columns->rowCount(), 2);
        QCOMPARE(columns->index(1).data(ColumnsModel::KindRole).toInt(), int(Kind::Medication));
        const QVariantMap doses = columns->index(1).data(ColumnsModel::DosesRole).toMap();
        QCOMPARE(doses[QStringLiteral("text")].toString(), QStringLiteral("9 doses taken and 1 skipped."));
        QCOMPARE(doses[QStringLiteral("count")].toInt(), 2);
        QVERIFY(app.finishTidy());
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
            return app.tidy()->columns()->index(row).data(ColumnsModel::JoinRole).toInt();
        };
        const auto records = [&app] { return app.mainMeasure()->records.size(); };
        app.importFile(write(file));
        QVERIFY(!app.tidy()->nothingNew());
        app.tidy()->columns()->setName(0, QStringLiteral("Loudness"));
        QVERIFY(app.finishTidy());

        // The file's name and the new name of the data set make no difference.
        app.importFile(write(file, QStringLiteral("other.csv")));
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        QVERIFY(app.tidy()->nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(holds(), QStringLiteral("Loudness, Note"));
        QCOMPARE(records(), size_t(3));

        // Unless the user wants a copy.
        app.importFile(write(file));
        app.tidy()->columns()->setJoin(0, int(Join::Separate));
        QVERIFY(!app.tidy()->nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(), QStringLiteral("Loudness, Note, Noise"));
        app.editData();
        app.takeOut(app.tidy()->columns()->index(2).data(ColumnsModel::KeyRole).toString());

        // More records go into the data sets that are there.
        app.importFile(write(file + "2026-01-04,60,c\n"));
        QCOMPARE(join(0), int(Join::KeepOld));
        QVERIFY(!app.tidy()->nothingNew());
        QVERIFY(app.finishTidy());
        QCOMPARE(holds(), QStringLiteral("Loudness, Note"));
        QCOMPARE(records(), size_t(4));

        // Values that differ are asked about, and nothing is saved until then.
        app.importFile(write("Date,Noise\n2026-01-03,45\n2026-01-04,61\n2026-01-05,30\n"));
        QCOMPARE(join(0), int(Join::Ask));
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidy()->error().isEmpty());
        QCOMPARE(records(), size_t(4));
        // Leaving it out is an answer too.
        app.tidy()->columns()->setLeftOut(0, true);
        QVERIFY(!app.finishTidy());
        QCOMPARE(app.tidy()->error(), QStringLiteral("Everything is left out. Choose something else for at least one column."));
        app.tidy()->columns()->setLeftOut(0, false);
        QCOMPARE(join(0), int(Join::Ask));
        app.tidy()->columns()->setJoin(0, int(Join::UseNew));
        QVERIFY(app.finishTidy());
        QCOMPARE(records(), size_t(5));
        QCOMPARE(app.mainMeasure()->records[3].text, std::string("61"));

        // It is saved, and dates that have to be asked about are compared afterwards.
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(again.mainMeasure()->records.size(), size_t(5));
        again.importFile(write("Date,Noise\n01/02/2026,50\n01/03/2026,45\n"));
        QVERIFY(!again.tidy()->nothingNew());
        again.tidy()->setDateOrder(int(DateOrder::MonthFirst));
        QVERIFY(again.tidy()->nothingNew());
        again.tidy()->setDateOrder(int(DateOrder::DayFirst));
        QVERIFY(!again.tidy()->nothingNew());

        // The same goes for a file with two date columns.
        again.importFile(write("Date,Noise,Sent\n2026-01-02,50,2026-03-01\n2026-01-03,45,2026-03-02\n"));
        again.tidy()->columns()->setLeftOut(0, false);
        QVERIFY(!again.tidy()->nothingNew());
        again.tidy()->setDateColumn(0);
        QCOMPARE(again.tidy()->columns()->index(0).data(ColumnsModel::JoinRole).toInt(), int(Join::KeepOld));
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
        QFile log(folder.filePath(QStringLiteral("my-data/import-log.txt")));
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
        app.tidy()->columns()->setKind(rowNamed(app.tidy()->columns(), QStringLiteral("Score")), int(Kind::Note));
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
    }

    void asksForCorrections()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Steps\n03/04/2026,5,10\n05/04/2026,6,20\n"));
        QCOMPARE(app.tidy()->dateOrders().size(), 2);
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidy()->error().isEmpty());
        app.tidy()->setDateOrder(int(DateOrder::DayFirst));
        QCOMPARE(app.tidy()->error(), QString());

        ColumnsModel *columns = app.tidy()->columns();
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
        app.tidy()->columns()->setLeftOut(0, true);
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidy()->error().isEmpty());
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
        ColumnsModel *columns = app.tidy()->columns();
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
        QCOMPARE(app.tidy()->dateColumns().size(), 1);
        QCOMPARE(app.tidy()->dateColumn(), 0);

        // The blank in "Fixed" is no problem unless that column is chosen.
        app.importFile(write("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6,\n"));
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        QCOMPARE(app.tidy()->dateColumns().size(), 2);
        QCOMPARE(app.tidy()->dateColumn(), -1);
        QCOMPARE(app.tidy()->dateText(), QString());
        // Each is shown by name with its first rows, next to the rest of those rows.
        const QVariantMap fixed = app.tidy()->dateColumns()[1].toMap();
        QCOMPARE(fixed[QStringLiteral("name")].toString(), QStringLiteral("Fixed"));
        QCOMPARE(fixed[QStringLiteral("values")].toStringList(), QStringList({QStringLiteral("2026-02-01"), QString()}));
        QCOMPARE(fixed[QStringLiteral("blank")].toInt(), 1);
        QCOMPARE(app.tidy()->otherColumns().size(), 1);
        QCOMPARE(app.tidy()->otherColumns()[0].toMap()[QStringLiteral("name")].toString(), QStringLiteral("Cost"));
        QCOMPARE(app.tidy()->columns()->rowCount(), 1); // neither date column is data yet
        QVERIFY(!app.finishTidy());
        QVERIFY(!app.tidy()->error().isEmpty());
        QVERIFY(!app.hasData());

        app.tidy()->columns()->setName(0, QStringLiteral("Price"));
        app.tidy()->setDateColumn(1);
        QCOMPARE(app.tidy()->dateColumn(), 1);
        QCOMPARE(app.tidy()->error(), QString());
        QVERIFY(!app.finishTidy());
        QVERIFY(app.problem()[QStringLiteral("canAdjust")].toBool());
        app.adjustColumns();

        app.tidy()->setDateColumn(0); // the app's own guess has to be confirmed too
        QCOMPARE(app.tidy()->dateColumn(), 0);
        QCOMPARE(app.tidy()->columns()->rowCount(), 2);
        QCOMPARE(rowNamed(app.tidy()->columns(), QStringLiteral("Price")), 0);
        QVERIFY(app.finishTidy());
        QCOMPARE(toQt(app.mainMeasure()->records[0].when.day), QDate(2026, 1, 1));

        // A mistake that no choice can solve is still reported at once.
        app.cancelTidy();
        app.importFile(write("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6\n"));
        QVERIFY(!app.problem().isEmpty());
        QVERIFY(!app.problem()[QStringLiteral("canAdjust")].toBool());
    }

    // The app asks once whether the same amount twice is one or two, and only when it matters.
    void sameAmountTwice()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        const QByteArray file = "Date,Amount\n2026-01-01,5\n2026-01-01,12\n2026-01-02,5\n2026-01-02,5\n";
        app.importFile(write(file));
        TidyModel &tidy = *app.tidy();
        QVERIFY(tidy.repeats().contains(QStringLiteral("5 on Jan 2, 2026")));
        QVERIFY(!app.finishTidy());
        QVERIFY(!tidy.error().isEmpty());
        tidy.columns()->setCombine(0, int(Combine::Average));
        QVERIFY(tidy.repeats().isEmpty());
        tidy.columns()->setCombine(0, int(Combine::Total));
        tidy.setRepeatsCount(1);
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureSeries(0).values[0].value(), 17.0);
        QCOMPARE(app.measureSeries(0).values[1].value(), 10.0);

        app.importFile(write(file)); // again
        QVERIFY(tidy.nothingNew() && tidy.repeats().isEmpty());
        app.cancelTidy();
        app.importFile(write(file + "2026-01-01,5\n")); // a purchase that came in later
        QVERIFY(!tidy.nothingNew() && !tidy.repeats().isEmpty());
        tidy.setRepeatsCount(1);
        QVERIFY(app.finishTidy());
        QCOMPARE(app.measureSeries(0).values[0].value(), 22.0);
        QCOMPARE(app.mainMeasure()->records.size(), size_t(5));
    }

    // Two yes answers or two moods are never added up.
    void onlySensibleWays()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.createProject(QStringLiteral("Mine"));
        app.importFile(write("Date,Mood,Walk,Noise\n2026-01-01,5,yes,40\n2026-01-02,6,no,50\n2026-01-03,7,yes,45\n"));
        const auto ways = [&](const char *name) {
            ColumnsModel *columns = app.tidy()->columns();
            return columns->index(rowNamed(columns, QLatin1String(name))).data(ColumnsModel::CombinesRole).toList();
        };
        QVERIFY(!ways("Mood").contains(int(Combine::Total)));
        QVERIFY(!ways("Walk").contains(int(Combine::Total)) && !ways("Walk").contains(int(Combine::Average)));
        QVERIFY(ways("Noise").contains(int(Combine::Total)));
    }
};

QTEST_GUILESS_MAIN(TestImport)
#include "test_import.moc"
