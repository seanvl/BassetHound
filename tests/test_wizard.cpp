// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "helpers.h"
#include "recipes.h"

#include <QLocale>
#include <QTest>

#include <chrono>

using namespace basset;

// Gives made-up records as soon as it is asked.
struct MadeUpHealth : HealthReader
{
    explicit MadeUpHealth(const HealthRecords &records) : records(records) {}
    void start(Kinds kinds) override
    {
        HealthRecords wanted = records;
        if (!kinds.sleep)
            wanted.sleep.clear();
        if (!kinds.steps)
            wanted.steps.clear();
        emit finished(wanted, {});
    }
    HealthRecords records;
};

class TestWizard : public QObject
{
    Q_OBJECT

    static constexpr int First = 20000;
    static constexpr int Days = 20;

    // A mood each day, above 0 on every other one, and one about the whole day on every fourth.
    static HealthRecords records()
    {
        HealthRecords records;
        records.today = Day(First + Days);
        for (int day = First; day < First + Days; ++day) {
            const auto at = [day](int hour) { return HealthRecords::Moment{(day * 24LL + hour) * 3'600'000, 0}; };
            records.moods.push_back({at(12), day % 2 ? 0.5 : -0.5, false});
            if (day % 4 == 0)
                records.moods.push_back({at(20), 0.9, true});
            records.sleep.push_back({at(0), at(7)});
            records.steps.push_back({Day(day), 1000.0 + day});
        }
        return records;
    }

    static void start(AppModel &app, const HealthRecords &records = TestWizard::records())
    {
        app.setGuided(true);
        app.setHealth(std::make_unique<MadeUpHealth>(records));
        app.createProject(QStringLiteral("Mine"));
        app.importHealth(true, true, true);
    }

    static QString id(const AppModel &app, const QString &name)
    {
        for (const QVariant &row : app.projects()) {
            if (row.toMap()[QStringLiteral("name")] == name)
                return row.toMap()[QStringLiteral("id")].toString();
        }
        return {};
    }

    static QString answer(const AppModel &app, const QString &step)
    {
        const QVariantList answers = const_cast<AppModel &>(app).wizard()->answers();
        for (const QVariant &row : answers) {
            if (row.toMap()[QStringLiteral("step")] == step)
                return row.toMap()[QStringLiteral("answer")].toString();
        }
        return {};
    }

    static QVariantMap option(AppModel &app, const QString &text)
    {
        for (const QVariant &row : app.wizard()->options()) {
            if (row.toMap()[QStringLiteral("text")] == text)
                return row.toMap();
        }
        return {};
    }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }

    void theUsualAnswersOneByOne()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            start(app);
            WizardModel &wizard = *app.wizard();
            QCOMPARE(app.page(), QStringLiteral("ask"));
            QCOMPARE(wizard.step(), QStringLiteral("goal"));
            QCOMPARE(wizard.count(), 3);
            QVERIFY(option(app, QStringLiteral("What goes with my mood"))[QStringLiteral("chosen")].toBool());
            QVERIFY(!app.hasData()); // nothing is saved before the last one
            app.nextQuestion();
            QCOMPARE(wizard.step(), QStringLiteral("good"));
            QVERIFY(option(app, QStringLiteral("Anything above Neutral"))[QStringLiteral("hint")].toString().contains(u"15 days"));
            app.nextQuestion();
            QCOMPARE(wizard.step(), QStringLiteral("kinds"));
            QVERIFY(wizard.text().contains(QStringLiteral("5 times")));
            app.previousQuestion();
            QCOMPARE(wizard.step(), QStringLiteral("good"));
            app.nextQuestion();
            app.nextQuestion();
            // Sleep and steps fit on the chart, so there is nothing more to ask.
            QCOMPARE(app.page(), QStringLiteral("chart"));
            QVERIFY(app.asYesNo());
            QCOMPARE(app.measureName(), QStringLiteral("Mood"));
            QCOMPARE(app.layers().size(), 2);
            QCOMPARE(app.mainMeasure()->records.size(), size_t(25));
            QCOMPARE(wizard.answers().size(), 3);
            QCOMPARE(answer(app, QStringLiteral("kinds")), QStringLiteral("They all count"));
        }
        AppModel app(folder.path());
        app.openProject(id(app, QStringLiteral("Mine")));
        QVERIFY(app.asYesNo());
        QVERIFY(app.wizard()->answers().isEmpty()); // only right after the import
    }

    void skippingIsTheSame()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app);
        app.skipQuestions();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QVERIFY(app.asYesNo());
        QCOMPARE(app.layers().size(), 2);
    }

    void groupsOfMyOwn()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            start(app);
            app.nextQuestion();
            app.wizard()->choose(QStringLiteral("groups"));
            QVERIFY(app.wizard()->isGrouping());
            QCOMPARE(app.groups()->groupList().size(), 3);
            app.groups()->join(1);
            app.groups()->rename(0, {});
            app.nextQuestion(); // a group needs a name first
            QCOMPARE(app.wizard()->step(), QStringLiteral("good"));
            QCOMPARE(app.groups()->wrong(), 0);
            app.groups()->rename(0, QStringLiteral("Sunny"));
            app.nextQuestion();
            app.previousQuestion(); // what was made is still there
            app.wizard()->choose(QStringLiteral("groups"));
            QCOMPARE(app.groups()->groupList().size(), 2);
            app.skipQuestions();
            QCOMPARE(app.page(), QStringLiteral("chart"));
            QVERIFY(app.asGroups());
            QVERIFY(answer(app, QStringLiteral("good")).startsWith(QStringLiteral("Sunny, ")));
        }
        AppModel app(folder.path());
        app.openProject(id(app, QStringLiteral("Mine")));
        QVERIFY(app.asGroups());
        QCOMPARE(app.mainMeasure()->reading.groups.front().name, std::string("Sunny"));
    }

    void onlyOneKindOfMood()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            start(app);
            app.nextQuestion();
            app.nextQuestion();
            app.wizard()->choose(QStringLiteral("daily"));
            app.nextQuestion();
            QCOMPARE(app.mainMeasure()->shown().size(), size_t(5));
            QCOMPARE(app.mainMeasure()->records.size(), size_t(25)); // none of them is lost
        }
        {
            AppModel app(folder.path());
            app.openProject(id(app, QStringLiteral("Mine")));
            QCOMPARE(app.mainMeasure()->shown().size(), size_t(5));
        }
        // A new project starts with all of them, and asks for itself.
        AppModel app(folder.path());
        app.setGuided(true);
        app.setHealth(std::make_unique<MadeUpHealth>(records()));
        app.createProject(QStringLiteral("Other"));
        app.importHealth(true, false, false);
        QCOMPARE(app.wizard()->step(), QStringLiteral("good"));
        app.wizard()->choose(QStringLiteral("levels"));
        app.nextQuestion();
        QCOMPARE(app.wizard()->step(), QStringLiteral("kinds"));
        app.nextQuestion();
        QVERIFY(!app.asYesNo());
        QCOMPARE(app.mainMeasure()->shown().size(), size_t(25));
        app.openProject(id(app, QStringLiteral("Mine")));
        QVERIFY(app.asYesNo());
        QCOMPARE(app.mainMeasure()->shown().size(), size_t(5));
    }

    void answersCanChange()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app);
        app.skipQuestions();
        app.changeAnswer(QStringLiteral("good"));
        QCOMPARE(app.page(), QStringLiteral("ask"));
        QCOMPARE(app.wizard()->count(), 1);
        app.wizard()->choose(QStringLiteral("levels"));
        app.previousQuestion(); // never mind
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QVERIFY(app.asYesNo());
        app.changeAnswer(QStringLiteral("good"));
        app.wizard()->choose(QStringLiteral("levels"));
        app.nextQuestion();
        QVERIFY(!app.asYesNo());
        app.changeAnswer(QStringLiteral("good"));
        app.wizard()->choose(QStringLiteral("groups"));
        app.nextQuestion();
        QVERIFY(app.asGroups());

        app.changeAnswer(QStringLiteral("kinds"));
        app.wizard()->choose(QStringLiteral("momentary"));
        app.nextQuestion();
        QCOMPARE(app.mainMeasure()->shown().size(), size_t(20));
        QCOMPARE(app.mainMeasure()->reading.groups.size(), size_t(3));
        app.changeAnswer(QStringLiteral("kinds"));
        QVERIFY(option(app, QStringLiteral("Only how I felt at the time"))[QStringLiteral("chosen")].toBool());
        app.wizard()->choose(QStringLiteral("all"));
        app.nextQuestion();
        QCOMPARE(app.mainMeasure()->shown().size(), size_t(25));
        QVERIFY(app.asGroups());

        app.changeAnswer(QStringLiteral("goal"));
        app.wizard()->choose(option(app, QStringLiteral("What goes with Sleep"))[QStringLiteral("key")].toString());
        app.nextQuestion();
        QCOMPARE(app.measureName(), QStringLiteral("Sleep"));
        QCOMPARE(answer(app, QStringLiteral("goal")), QStringLiteral("What goes with Sleep"));
        QCOMPARE(answer(app, QStringLiteral("good")), QString()); // that was about the mood
        app.changeAnswer(QStringLiteral("goal"));
        app.wizard()->choose(option(app, QStringLiteral("What goes with my mood"))[QStringLiteral("key")].toString());
        app.nextQuestion();
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));
        // Closing the line about it keeps the answers, for changing them later.
        QVERIFY(app.wizard()->isNews());
        app.wizard()->closeNews();
        QVERIFY(!app.wizard()->isNews());
        QVERIFY(!app.wizard()->summary().isEmpty());
        QCOMPARE(answer(app, QStringLiteral("goal")), QStringLiteral("What goes with my mood"));
    }

    // The questions about mood are only there for a chart about mood.
    void anotherGoalAsksLess()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app);
        app.wizard()->choose(option(app, QStringLiteral("What goes with Steps"))[QStringLiteral("key")].toString());
        QCOMPARE(app.wizard()->count(), 1);
        app.nextQuestion();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.measureName(), QStringLiteral("Steps"));
    }

    void everyDetailIsOneTapAway()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app);
        app.nextQuestion();
        app.nextQuestion();
        app.showDetails();
        QCOMPARE(app.page(), QStringLiteral("tidy"));
        app.showQuestions();
        QCOMPARE(app.wizard()->step(), QStringLiteral("kinds"));
        app.showDetails();
        ColumnsModel &columns = *app.tidy()->columns();
        columns.setAsYesNo(rowNamed(&columns, QStringLiteral("Mood")), false); // the last word
        QVERIFY(app.finishTidy());
        QVERIFY(!app.asYesNo());

        app.showImport();
        app.importHealth(true, true, true);
        QCOMPARE(app.page(), QStringLiteral("ask"));
        QVERIFY(app.tidy()->nothingNew());
        app.nextQuestion();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QVERIFY(app.wizard()->summary().isEmpty());
    }

    // However many there are, each can be chosen, and the one with the most records comes first.
    void everyMedicationCanBeChosen()
    {
        HealthRecords many = records();
        for (int number = 0; number < 8; ++number) {
            const std::string name = std::string("Example ") + char('A' + number) + " 20 mg Tablet";
            for (int day = First; day < First + 5 + number; ++day)
                many.doses.push_back({{(day * 24LL + 8) * 3'600'000, 0}, name, 1, day == First + 2});
        }
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setGuided(true);
        app.setHealth(std::make_unique<MadeUpHealth>(many));
        app.createProject(QStringLiteral("Mine"));
        app.importHealth(true, true, true, true);
        WizardModel &wizard = *app.wizard();
        QCOMPARE(wizard.step(), QStringLiteral("goal"));
        QCOMPARE(app.tidy()->goals().size(), 3 + 8 + 8 + 1);
        QCOMPARE(wizard.options().size(), 3 + 1 + 1 + 1); // helps, skipped, and just looking
        QCOMPARE(wizard.options().last().toMap()[QStringLiteral("key")].toString(), QStringLiteral("look"));
        QVERIFY(!wizard.isPicking());
        wizard.choose(QStringLiteral("dose:*"));
        QVERIFY(wizard.isPicking());
        PickList &picks = *wizard.picks();
        QCOMPARE(picks.total(), 8);
        QCOMPARE(picks.ticked().size(), 1); // so that there is an answer
        QCOMPARE(option(app, QStringLiteral("Whether a medication helps"))[QStringLiteral("hint")].toString(), QStringLiteral("Example H"));
        picks.setSearch(QStringLiteral("example a"));
        QCOMPARE(picks.found(), 1);
        QString key;
        for (int row = 0; row < picks.rowCount(); ++row) {
            if (picks.data(picks.index(row), PickList::NameRole) == QStringLiteral("Example A"))
                key = picks.data(picks.index(row), PickList::KeyRole).toString();
        }
        wizard.choose(key);
        QCOMPARE(picks.ticked(), QStringList(key));
        QCOMPARE(picks.search(), QStringLiteral("example a")); // the list stays as it is
        wizard.choose(QStringLiteral("dose:*")); // is there already
        QCOMPARE(picks.ticked(), QStringList(key));
        wizard.choose(QStringLiteral("skip:*")); // another list, from its start
        QCOMPARE(picks.total(), 8);
        QCOMPARE(picks.search(), QString());
        QVERIFY(picks.ticked().first().startsWith(QStringLiteral("skip:")));
        wizard.choose(QStringLiteral("look"));
        QVERIFY(!wizard.isPicking());
        wizard.choose(key);
        QVERIFY(option(app, QStringLiteral("Whether a medication helps"))[QStringLiteral("chosen")].toBool());
        app.skipQuestions();
        QCOMPARE(app.page(), QStringLiteral("choose"));
        app.finishChoosing();
        QCOMPARE(app.layers().first().toMap()[QStringLiteral("name")].toString(), QStringLiteral("Example A"));
        QCOMPARE(answer(app, QStringLiteral("goal")), QStringLiteral("Whether Example A helps"));
        // The same list is there for changing the answer, and turning back changes nothing.
        app.changeAnswer(QStringLiteral("goal"));
        QVERIFY(wizard.isPicking());
        QCOMPARE(picks.total(), 8);
        QCOMPARE(picks.ticked().size(), 1);
        wizard.choose(QStringLiteral("skip:*"));
        app.previousQuestion();
        QVERIFY(!wizard.isPicking());
        QCOMPARE(answer(app, QStringLiteral("goal")), QStringLiteral("Whether Example A helps"));
    }

    void turningBackSavesNothing()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        start(app);
        app.previousQuestion();
        QCOMPARE(app.page(), QStringLiteral("import"));
        QVERIFY(!app.hasData());
        QVERIFY(app.wizard()->step().isEmpty());
    }

    void aFileWithNothingToAsk()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setGuided(true);
        app.createProject(QStringLiteral("Noise"));
        app.importFile(write("Date,Noise\n2026-01-01,40\n2026-01-02,50\n"));
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.measureName(), QStringLiteral("Noise"));
        QVERIFY(!app.wizard()->summary().isEmpty());
        // What comes later goes with it, and is not a question either.
        app.importFile(write("Date,Walk\n2026-01-01,yes\n2026-01-02,no\n"));
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.measureName(), QStringLiteral("Noise"));
        QCOMPARE(app.layers().size(), 1);
    }

    void skippingStopsWhereItCanNotGuess()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setGuided(true);
        app.createProject(QStringLiteral("House"));
        app.importFile(write("Reported,Cost,Fixed\n2026-01-01,5,2026-02-01\n2026-01-02,6,2026-02-03\n"));
        QCOMPARE(app.wizard()->step(), QStringLiteral("date"));
        app.skipQuestions();
        app.nextQuestion();
        QCOMPARE(app.page(), QStringLiteral("ask"));
        QVERIFY(!app.hasData());
        app.tidy()->setDateColumn(1);
        app.nextQuestion();
        QCOMPARE(app.page(), QStringLiteral("chart"));
        QCOMPARE(app.mainMeasure()->records.front().when.day, Day(20485));
    }

    void changedValuesAreOneQuestion()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setGuided(true);
        for (const bool useNew : {true, false}) {
            app.createProject(useNew ? QStringLiteral("New") : QStringLiteral("Old"));
            // Names of their own, as both projects would share the data otherwise.
            const QByteArray name = useNew ? "Noise" : "Light";
            app.importFile(write("Date," + name + "\n2026-01-01,40\n2026-01-02,50\n2026-01-03,45\n"));
            app.importFile(write("Date," + name + "\n2026-01-01,40\n2026-01-02,55\n2026-01-03,45\n2026-01-04,60\n"));
            QCOMPARE(app.wizard()->step(), QStringLiteral("changed"));
            QVERIFY(app.wizard()->text().contains(QStringLiteral("55")));
            app.wizard()->choose(useNew ? QStringLiteral("new") : QStringLiteral("old"));
            app.nextQuestion();
            QCOMPARE(app.page(), QStringLiteral("chart"));
            const DataSet &set = *app.mainMeasure();
            QCOMPARE(set.records.size(), size_t(4));
            QCOMPARE(set.records[1].text, std::string(useNew ? "55" : "50"));
            QCOMPARE(set.replaced.size(), size_t(useNew ? 1 : 0)); // the old one is kept there
        }
    }

    void manyColumnsAreInGroups()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        app.setGuided(true);
        app.createProject(QStringLiteral("House"));
        QByteArray text("Day");
        for (const char *room : {"Hall", "Attic", "Living room"}) {
            for (const char *what : {"light", "noise", "humidity", "warmth"})
                text += QByteArray(",") + room + ' ' + what;
        }
        for (int day = 10; day < 30; ++day) {
            text += "\n2025-01-" + QByteArray::number(day);
            for (int i = 1; i <= 12; ++i)
                text += ',' + QByteArray::number((day * i) % 17 + 0.5);
        }
        app.importFile(write(text, QStringLiteral("rooms.csv")));
        WizardModel &wizard = *app.wizard();
        QCOMPARE(wizard.options().size(), 3); // the first one, something else, and just looking
        QVERIFY(option(app, QStringLiteral("What goes with Hall light"))[QStringLiteral("chosen")].toBool());
        wizard.choose(QStringLiteral("with:*"));
        PickList &picks = *wizard.picks();
        QCOMPARE(picks.total(), 11);
        QString noise;
        picks.setSearch(QStringLiteral("attic noise"));
        QCOMPARE(picks.found(), 1);
        for (int row = 0; row < picks.rowCount(); ++row)
            noise += picks.data(picks.index(row), PickList::KeyRole).toString();
        wizard.choose(noise);
        QCOMPARE(wizard.options().size(), 3); // they stay where they are
        QVERIFY(!option(app, QStringLiteral("What goes with Hall light"))[QStringLiteral("chosen")].toBool());
        QCOMPARE(option(app, QStringLiteral("What goes with something else"))[QStringLiteral("hint")].toString(), QStringLiteral("Attic noise"));
        app.nextQuestion();
        QCOMPARE(app.measureName(), QStringLiteral("Attic noise"));
        QCOMPARE(app.page(), QStringLiteral("choose"));
        LayerList &list = *app.layerList();
        const auto folds = [&list] {
            QStringList rooms;
            for (int row = 0; row < list.rowCount(); ++row) {
                if (!list.data(list.index(row), LayerList::FoldRole).toString().isEmpty())
                    rooms.append(list.data(list.index(row), LayerList::GroupRole).toString());
            }
            return rooms;
        };
        QCOMPARE(folds().size(), 3);
        const int closed = list.rowCount();
        list.showAll(folds()[2]);
        QCOMPARE(list.rowCount(), closed + 4);
        for (int row = 0; row < list.rowCount(); ++row) {
            if (list.data(list.index(row), LayerList::NameRole).toString() == QStringLiteral("Living room warmth")
                && !list.data(list.index(row), LayerList::HeadingOnlyRole).toBool())
                list.tick(list.data(list.index(row), LayerList::KeyRole).toString());
        }
        QCOMPARE(list.onCount(), 1);
        list.close(folds()[2]);
        QCOMPARE(list.rowCount(), closed + 1); // what is ticked stays in sight
        app.finishChoosing();
        QCOMPARE(app.layers().size(), 1);
        QVERIFY(app.wizard()->summary().contains(QStringLiteral("12 things")));
    }

    // What was left out before there were questions is one tap away.
    void leftOutDataComesBack()
    {
        QTemporaryDir folder;
        QString key;
        {
            AppModel app(folder.path());
            app.openSample();
            app.editData();
            ColumnsModel &columns = *app.tidy()->columns();
            const int row = rowNamed(&columns, QStringLiteral("Sleep"));
            key = QStringLiteral("data:") + columns.index(row).data(ColumnsModel::KeyRole).toString();
            columns.setLeftOut(row, true);
            QVERIFY(app.finishTidy());
            QCOMPARE(app.layers().size(), 0);
        }
        AppModel app(folder.path());
        app.openProject(app.projects()[0].toMap()[QStringLiteral("id")].toString());
        const int off = app.layerList()->offCount();
        app.addLayer(key);
        QCOMPARE(app.layers().size(), 1);
        QCOMPARE(app.layerList()->offCount(), off - 1);
        QVERIFY(app.layerAnswer(key, 0).contains(QStringLiteral("verdict")));
    }
};

QTEST_GUILESS_MAIN(TestWizard)
#include "test_wizard.moc"
