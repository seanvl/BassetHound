// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// The list on the screen for managing data, and what is changed there.

#include "convert.h"
#include "helpers.h"
#include "store.h"

#include <QSignalSpy>
#include <QTest>

using namespace basset;

class TestDataList : public QObject
{
    Q_OBJECT

    // The rows as the screen shows them, with two spaces for each level.
    static QStringList rows(AppModel &app) { return rows(app.dataList()); }
    static QStringList rows(const LongList *data)
    {
        QStringList list;
        for (int i = 0; i < data->rowCount(); ++i) {
            const QModelIndex row = data->index(i);
            const QString fold = row.data(DataList::FoldRole).toString();
            QStringList parts{row.data(DataList::NameRole).toString(), row.data(DataList::AboutRole).toString(),
                              row.data(DataList::CountRole).toString()};
            parts.removeAll(QString());
            list.append(QString(row.data(DataList::LevelRole).toInt() * 2, u' ')
                        + (fold == QStringLiteral("open") ? QStringLiteral("- ") : fold.isEmpty() ? QString() : QStringLiteral("+ "))
                        + parts.join(QStringLiteral(": ")));
        }
        return list;
    }
    static QString idOf(AppModel &app, const QString &name)
    {
        for (const auto &column : app.tidy()->columns()->columns()) {
            if (toQt(column.reading.name) == name)
                return column.key;
        }
        return {};
    }
    // A project with a mood, and medications with so many doses each. Those with a small first
    // letter are archived.
    static void make(const QTemporaryDir &folder, const QList<std::pair<QString, int>> &medications)
    {
        Project project;
        project.id = "one";
        project.name = "Mine";
        const auto add = [&](const QString &name, Kind kind, int records) {
            DataSet set;
            set.id = "id-" + name.toStdString();
            set.source = "Apple Health";
            set.reading.name = name.toStdString();
            set.reading.kind = kind;
            set.reading.medication.plan.archived = kind == Kind::Medication && name.front().isLower();
            for (int i = 0; i < records; ++i)
                set.records.push_back({When{Day(20000 + i)}, kind == Kind::Mood ? "0.5" : i % 2 ? "20 mg" : "10 mg"});
            project.dataSets.push_back(set);
        };
        add(QStringLiteral("Mood"), Kind::Mood, 3);
        for (const auto &[name, records] : medications)
            add(name, Kind::Medication, records);
        if (!ProjectStore(folder.path()).save(project).isEmpty())
            qFatal("This project can't be saved");
    }
    static QStringList names(AppModel &app)
    {
        QStringList list;
        for (const auto &column : app.tidy()->columns()->columns())
            list.append(toQt(column.reading.name));
        return list;
    }
    static QVariant value(AppModel &app, const QString &name, int role)
    {
        const ColumnsModel *columns = app.tidy()->columns();
        return columns->index(columns->rowOf(idOf(app, name))).data(role);
    }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void medicationsAreGrouped()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Rare"), 2}, {QStringLiteral("Often"), 40}, {QStringLiteral("zold"), 1}, {QStringLiteral("aold"), 50}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        QCOMPARE(app.page(), QStringLiteral("data"));
        const QStringList closed{
            QStringLiteral("- Measures: 1"), QStringLiteral("  Mood: chart opens on it"),
            QStringLiteral("- Medications: 4"),
            QStringLiteral("  - Current: 2, most used first"), QStringLiteral("    Often: 40"), QStringLiteral("    Rare: 2"),
            QStringLiteral("  + Archived in Apple Health: 2")};
        QCOMPARE(rows(app), closed);

        // Opening a group only adds rows, so that the list does not jump.
        QSignalSpy resets(app.dataList(), &QAbstractItemModel::modelReset);
        QSignalSpy added(app.dataList(), &QAbstractItemModel::rowsInserted);
        app.dataList()->toggle(QStringLiteral("archived"));
        const QStringList opened{QStringLiteral("    aold: Oct 2024 to Nov 2024 \u00b7 50 doses"),
                                 QStringLiteral("    zold: Oct 2024 \u00b7 1 dose")};
        QCOMPARE(rows(app).mid(7), opened);
        QCOMPARE(resets.size(), 0);
        QCOMPARE(added.size(), 1);
        app.dataList()->toggle(QStringLiteral("archived"));
        QCOMPARE(rows(app), closed);
        app.dataList()->toggle(QStringLiteral("medications"));
        QCOMPARE(rows(app).size(), 3);

        // A search looks in closed groups too.
        app.dataList()->setSearch(QStringLiteral(" OLD "));
        QCOMPARE(app.dataList()->found(), 2);
        QCOMPARE(rows(app).first(), QStringLiteral("Archived in Apple Health: 2"));
        app.dataList()->setSearch(QStringLiteral("nothing"));
        QCOMPARE(app.dataList()->found(), 0);
        QVERIFY(rows(app).isEmpty());
        app.dataList()->setSearch({});
        QCOMPARE(rows(app).size(), 3);
    }

    void longListsStayShort()
    {
        QList<std::pair<QString, int>> many;
        for (int i = 0; i < 12; ++i)
            many.append({QStringLiteral("Now %1").arg(i), 50 - i});
        for (int i = 0; i < 26; ++i)
            many.append({QStringLiteral("%1old").arg(QChar(u'a' + i)), 2});
        QTemporaryDir folder;
        make(folder, many);
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        QCOMPARE(rows(app).mid(3, 7), QStringList({QStringLiteral("  - Current: 12, most used first"), QStringLiteral("    Now 0: 50"),
            QStringLiteral("    Now 1: 49"), QStringLiteral("    Now 2: 48"), QStringLiteral("    Now 3: 47"),
            QStringLiteral("    Now 4: 46"), QStringLiteral("    + Show 7 more")}));
        app.dataList()->toggle(QStringLiteral("current/more"));
        QCOMPARE(rows(app)[16], QStringLiteral("    - Show fewer"));
        app.dataList()->toggle(QStringLiteral("current/more"));

        app.dataList()->toggle(QStringLiteral("archived"));
        QCOMPARE(rows(app).mid(10), QStringList({QStringLiteral("  - Archived in Apple Health: 26"), QStringLiteral("    + A to E: 5"),
            QStringLiteral("    + F to J: 5"), QStringLiteral("    + K to O: 5"), QStringLiteral("    + P to T: 5"),
            QStringLiteral("    + U to Z: 6")}));
        app.dataList()->toggle(QStringLiteral("archived/U to Z"));
        QCOMPARE(rows(app).size(), 22);
        QVERIFY(rows(app).last().startsWith(QStringLiteral("      zold")));
    }

    void rangesKeepLettersTogether()
    {
        QStringList names;
        for (int i = 0; i < 9; ++i)
            names.append(QStringLiteral("B%1").arg(i));
        names += {QStringLiteral("a"), QStringLiteral("C"), QStringLiteral("10 things")};
        const auto ranges = DataList::byLetter(names);
        QCOMPARE(ranges.size(), 1); // one name alone is no range
        QCOMPARE(ranges[0].names.size(), 12);
        QCOMPARE(ranges[0].title, QStringLiteral("1 to C"));
        QVERIFY(DataList::byLetter({}).isEmpty());
        QCOMPARE(DataList::byLetter({QString()}).size(), 1);
    }

    void changesAreSavedRightAway()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 4}});
        {
            AppModel app(folder.path());
            app.openProject(QStringLiteral("one"));
            app.editData();
            // Until the user picks one, it is what the chart opens on.
            QVERIFY(!app.dataList()->hasPicked());
            QCOMPARE(app.dataList()->column()[QStringLiteral("name")].toString(), QStringLiteral("Mood"));
            QVERIFY(app.dataList()->details()[QStringLiteral("isMain")].toBool());

            QSignalSpy saved(&app, &AppModel::projectChanged);
            QVERIFY(app.saveData()); // nothing to save
            QCOMPARE(saved.size(), 0);
            app.dataList()->pick(idOf(app, QStringLiteral("Often")));
            const int row = app.dataList()->details()[QStringLiteral("row")].toInt();
            app.tidy()->columns()->setByDose(row, true);
            app.tidy()->columns()->setName(row, QStringLiteral(" Daily  pill "));
            QCOMPARE(saved.size(), 0);
            QVERIFY(app.saveData());
            QCOMPARE(saved.size(), 1);
            QCOMPARE(app.page(), QStringLiteral("data")); // it stays there, with the same one
            QCOMPARE(app.dataList()->column()[QStringLiteral("name")].toString(), QStringLiteral("Daily pill"));
            QVERIFY(rows(app).contains(QStringLiteral("  Daily pill: 4")));

            app.addLayer(app.dataList()->details()[QStringLiteral("layer")].toString());
            QVERIFY(app.dataList()->details()[QStringLiteral("on")].toBool());
        }
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        QVERIFY(!app.dataList()->hasPicked());
        app.dataList()->pick(idOf(app, QStringLiteral("Daily pill")));
        QVERIFY(app.dataList()->column()[QStringLiteral("byDose")].toBool());
        QCOMPARE(app.dataList()->details()[QStringLiteral("about")].toString(), QStringLiteral("4 entries, Oct 4, 2024 to Oct 7, 2024"));
        // Taking it out goes back to the one that the chart opens on.
        app.takeOut(app.dataList()->picked());
        QVERIFY(!app.dataList()->hasPicked());
        QCOMPARE(app.dataList()->column()[QStringLiteral("name")].toString(), QStringLiteral("Mood"));
    }

    void aWrongNameIsNotSaved()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 4}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        app.dataList()->pick(idOf(app, QStringLiteral("Often")));
        const int row = app.dataList()->details()[QStringLiteral("row")].toInt();
        for (const char *wrong : {"", "mood"}) {
            app.tidy()->columns()->setName(row, QString::fromLatin1(wrong));
            QVERIFY(!app.saveData());
            QVERIFY(!app.closeData()); // the user stays, and sees what is wrong
            QCOMPARE(app.page(), QStringLiteral("data"));
            QVERIFY(!app.dataList()->column()[QStringLiteral("nameError")].toString().isEmpty());
            QVERIFY(rows(app).contains(QStringLiteral("  Often: 4")));
        }
        app.tidy()->columns()->setName(row, QStringLiteral("Other"));
        QVERIFY(app.saveData());
        QVERIFY(app.tidy()->error().isEmpty());
        QVERIFY(app.closeData());
        QCOMPARE(app.page(), QStringLiteral("chart"));
    }

    // The app says so, what was saved stays, and the user can go on.
    void saysWhenItCannotBeSaved()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 4}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        app.dataList()->pick(idOf(app, QStringLiteral("Often")));
        const int row = app.dataList()->details()[QStringLiteral("row")].toInt();
        app.tidy()->columns()->setName(row, QStringLiteral("Other"));

        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            app.saveData();
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        app.closeProblem();
        QVERIFY(rows(app).contains(QStringLiteral("  Often: 4")));
        // The next time it works, without typing it again.
        QVERIFY(app.saveData());
        QVERIFY(app.problem().isEmpty());
        QVERIFY(rows(app).contains(QStringLiteral("  Other: 4")));

        app.tidy()->columns()->setName(row, QStringLiteral("Third"));
        other->change([&] {
            app.closeData();
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.page(), QStringLiteral("chart"));
        app.editData();
        QVERIFY(rows(app).contains(QStringLiteral("  Other: 4")));
    }

    void severalAreChangedTogether()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}, {QStringLiteral("Twice"), 4}, {QStringLiteral("Once"), 1}, {QStringLiteral("old"), 2}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        DataList *list = app.dataList();
        list->tickAll(QStringLiteral("current")); // not yet
        QCOMPARE(list->ticked().size(), 0);
        QVERIFY(!app.changeSeveral({{QStringLiteral("byDose"), true}}));

        list->setSelecting(true);
        list->tickAll(QStringLiteral("current"));
        QCOMPARE(list->tickedFacts()[QStringLiteral("count")].toInt(), 3);
        QCOMPARE(list->tickedFacts()[QStringLiteral("doses")].toInt(), 2);
        QCOMPARE(list->tickedFacts()[QStringLiteral("measures")].toInt(), 0);
        QVERIFY(rows(app).contains(QStringLiteral("- Medications: 3 of 4")));
        QVERIFY(rows(app).contains(QStringLiteral("  - Current: 3 of 3")));
        list->tickAll(QStringLiteral("current"));
        QCOMPARE(list->ticked().size(), 0);

        list->tickAll(QStringLiteral("current"));
        list->tick(idOf(app, QStringLiteral("Mood")));
        QVERIFY(list->tickedFacts()[QStringLiteral("combines")].toList().contains(int(Combine::Lowest)));
        QVERIFY(!app.changeSeveral({})); // nothing chosen
        QVERIFY(app.severalDone().isEmpty());
        QSignalSpy saved(&app, &AppModel::projectChanged);
        QVERIFY(app.changeSeveral({{QStringLiteral("byDose"), true}, {QStringLiteral("combine"), int(Combine::Lowest)}}));
        QCOMPARE(saved.size(), 1); // all at once
        QCOMPARE(app.severalDone(), QStringLiteral("3 changed."));
        QCOMPARE(list->ticked().size(), 4); // for the next change
        QVERIFY(value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
        QVERIFY(value(app, QStringLiteral("Twice"), ColumnsModel::ByDoseRole).toBool());
        QVERIFY(!value(app, QStringLiteral("old"), ColumnsModel::ByDoseRole).toBool());
        QCOMPARE(value(app, QStringLiteral("Mood"), ColumnsModel::CombineRole).toInt(), int(Combine::Lowest));
        // A mood has no total, so that changes nothing.
        QVERIFY(!app.changeSeveral({{QStringLiteral("combine"), int(Combine::Total)}}));

        app.undoSeveral();
        QVERIFY(app.severalDone().isEmpty());
        QVERIFY(!value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
        QCOMPARE(value(app, QStringLiteral("Mood"), ColumnsModel::CombineRole).toInt(), int(Combine::Average));

        // Another change ends the time for undoing.
        QVERIFY(app.changeSeveral({{QStringLiteral("byDose"), true}}));
        app.setOnlyHere(idOf(app, QStringLiteral("old")), true);
        QVERIFY(app.severalDone().isEmpty());
        app.undoSeveral();
        QVERIFY(value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
    }

    void ticksStayWhenTheirGroupIsClosed()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}, {QStringLiteral("Twice"), 4}, {QStringLiteral("old"), 2}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        DataList *list = app.dataList();
        list->setSelecting(true);
        QSignalSpy told(list, &DataList::tickedChanged);
        list->toggle(QStringLiteral("medications"));
        QCOMPARE(list->wholes().size(), 1);
        list->tickAll(QStringLiteral("current"));
        QCOMPARE(list->ticked().size(), 2);
        QVERIFY(rows(app).contains(QStringLiteral("+ Medications: 2 of 3")));
        list->setSearch(QStringLiteral("old")); // a search hides them, and keeps them
        QCOMPARE(list->ticked().size(), 2);
        // Each screen that shows them hears that they are gone.
        told.clear();
        list->setSelecting(false);
        QVERIFY(told.size() > 0);
        QCOMPARE(list->ticked().size(), 0);
    }

    void severalAreTakenOut()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}, {QStringLiteral("Twice"), 4}, {QStringLiteral("old"), 2}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.addLayer(QStringLiteral("data:id-Often"));
        const int layers = int(app.layers().size());
        app.editData();
        const QStringList before = names(app);
        app.dataList()->setSelecting(true);
        QVERIFY(!app.takeOutSeveral()); // nothing is ticked
        app.dataList()->tickAll(QStringLiteral("current"));
        QVERIFY(app.takeOutSeveral());
        QCOMPARE(names(app), QStringList({QStringLiteral("Mood"), QStringLiteral("old")}));
        QCOMPARE(app.layers().size(), 0);
        QCOMPARE(app.dataList()->ticked().size(), 0);
        QCOMPARE(app.myData()->items().size(), 4); // nothing is deleted
        app.undoSeveral();
        QCOMPARE(names(app), before);
        QCOMPARE(app.layers().size(), layers);
        {
            AppModel again(folder.path());
            again.openProject(QStringLiteral("one"));
            again.editData();
            QCOMPARE(names(again), before);
            for (const auto &column : again.tidy()->columns()->columns())
                QVERIFY(column.facts.filled > 0); // with their entries
        }
        // Everything can go.
        app.dataList()->tickAll(QStringLiteral("measures"));
        for (const QString &name : before) {
            if (!app.dataList()->ticked().contains(idOf(app, name)))
                app.dataList()->tick(idOf(app, name));
        }
        QVERIFY(app.takeOutSeveral());
        QVERIFY(!app.hasData());
        QCOMPARE(app.page(), QStringLiteral("import"));
    }

    void severalOrNoneAreSaved()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}, {QStringLiteral("Twice"), 4}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.editData();
        app.dataList()->setSelecting(true);
        app.dataList()->tickAll(QStringLiteral("current"));
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        bool changed = true;
        bool taken = true;
        other->change([&] { // nobody else can write in the meantime
            changed = app.changeSeveral({{QStringLiteral("byDose"), true}});
            taken = app.takeOutSeveral();
            return true;
        });
        QVERIFY(!changed && !taken);
        QVERIFY(!app.problem().isEmpty());
        app.closeProblem();
        QVERIFY(app.severalDone().isEmpty());
        QCOMPARE(names(app).size(), 3);
        QVERIFY(!value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
        QCOMPARE(app.dataList()->ticked().size(), 2); // ready to try again
        QVERIFY(app.changeSeveral({{QStringLiteral("byDose"), true}}));

        // Undoing can fail too, and then there is another try.
        other->change([&] {
            app.undoSeveral();
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(app.severalDone(), QStringLiteral("2 changed."));
        QVERIFY(value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
        app.undoSeveral();
        QVERIFY(!value(app, QStringLiteral("Often"), ColumnsModel::ByDoseRole).toBool());
    }

    void whatIsOnTheChartComesFirst()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Rare"), 2}, {QStringLiteral("Often"), 6}, {QStringLiteral("old"), 1}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        ChartList *list = app.chartList();
        QCOMPARE(list->total(), 3 + 6); // with daylight and weather, and without the mood itself
        const QStringList none{
            QStringLiteral("- Not on the chart: 9"),
            QStringLiteral("  - Medications: 3"),
            QStringLiteral("    - Current: 2, most used first"), QStringLiteral("      Often: 6"), QStringLiteral("      Rare: 2"),
            QStringLiteral("    + Archived in Apple Health: 1"),
            QStringLiteral("  + Weather and daylight: 6")};
        QCOMPARE(rows(list), none);

        const QString rare = QStringLiteral("data:id-Rare");
        QCOMPARE(list->facts(rare)[QStringLiteral("on")].toBool(), false);
        QCOMPARE(list->facts(QStringLiteral("rain"))[QStringLiteral("weather")].toBool(), true);
        QCOMPARE(list->facts(QStringLiteral("daylight"))[QStringLiteral("weather")].toBool(), false);
        QCOMPARE(list->facts(QStringLiteral("daylight"))[QStringLiteral("lookedUp")].toBool(), true);
        QCOMPARE(list->facts(QStringLiteral("nothing"))[QStringLiteral("on")].toBool(), false);
        app.addLayer(rare);
        QCOMPARE(rows(list).mid(0, 3), QStringList({QStringLiteral("- On the chart: 1, at most 5"),
            QStringLiteral("  Rare: 2 entries"), QStringLiteral("- Not on the chart: 8")}));
        QCOMPARE(list->index(1).data(ChartList::TickedRole).toBool(), true);
        QCOMPARE(list->facts(rare)[QStringLiteral("on")].toBool(), true);

        // A search looks in closed groups too, and shows where each is.
        list->toggle(QStringLiteral("off"));
        QCOMPARE(rows(list).last(), QStringLiteral("+ Not on the chart: 8"));
        list->setSearch(QStringLiteral("r"));
        QVERIFY(rows(list).contains(QStringLiteral("  Rain")));
        QVERIFY(rows(list).contains(QStringLiteral("  Rare: 2 entries")));
        list->setSearch(QStringLiteral("nowhere"));
        QCOMPARE(list->rowCount(), 0);
        QCOMPARE(list->found(), 0);
        list->setSearch({});
        list->toggle(QStringLiteral("off"));

        // The number that fits is another one on a small screen.
        app.layerList()->setLimit(3);
        QCOMPARE(rows(list).first(), QStringLiteral("- On the chart: 1, at most 3"));
        app.removeLayer(rare);
        QCOMPARE(rows(list), none);
    }

    void aSwitchStaysWhenItCantBeSaved()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}, {QStringLiteral("Rare"), 2}});
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.addLayer(QStringLiteral("data:id-Often"));
        const QStringList before = rows(app.chartList());
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        for (const bool on : {true, false}) {
            other->change([&] { // nobody else can write in the meantime
                if (on)
                    app.addLayer(QStringLiteral("data:id-Rare"));
                else
                    app.removeLayer(QStringLiteral("data:id-Often"));
                return true;
            });
            QVERIFY(!app.problem().isEmpty());
            app.closeProblem();
            QCOMPARE(rows(app.chartList()), before);
        }
        app.addLayer(QStringLiteral("data:id-Rare")); // and then it works
        QCOMPARE(app.layers().size(), 2);
    }

    void myDataIsOneList()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Rare"), 2}, {QStringLiteral("Often"), 6}, {QStringLiteral("old"), 1}});
        AppModel app(folder.path());
        app.showMyData();
        MyDataList *list = app.myDataList();
        QCOMPARE(list->total(), 4);
        const QString health = QStringLiteral(" entries \u00b7 Apple Health");
        const QStringList most{
            QStringLiteral("- Measures: 1"), QStringLiteral("  Mood: 3") + health,
            QStringLiteral("- Medications: 3"),
            QStringLiteral("  - Current: 2, most entries first"), QStringLiteral("    Often: 6") + health, QStringLiteral("    Rare: 2") + health,
            QStringLiteral("  + Archived in Apple Health: 1")};
        QCOMPARE(rows(list), most);
        QCOMPARE(list->index(4).data(MyDataList::CellsRole).toStringList(),
                 QStringList({QStringLiteral("Apple Health"), QStringLiteral("6"), QStringLiteral("Oct 2024"), QStringLiteral("Mine")}));
        list->setOrder(QStringLiteral("name"));
        QCOMPARE(rows(list)[3], QStringLiteral("  - Current: 2"));
        QCOMPARE(rows(list)[4], QStringLiteral("    Often: 6") + health);
        list->setOrder(QStringLiteral("latest"));
        QCOMPARE(rows(list)[3], QStringLiteral("  - Current: 2, latest first"));
        list->setOrder(QStringLiteral("entries"));
        list->setSearch(QStringLiteral("OLD"));
        QCOMPARE(list->found(), 1);
        list->setSearch({});

        // What is deleted for good leaves the list, and its details close.
        list->pick(QStringLiteral("id-Rare"));
        QCOMPARE(list->details()[QStringLiteral("name")].toString(), QStringLiteral("Rare"));
        app.askToDelete(QStringLiteral("id-Rare"));
        app.deleteData(QStringLiteral("delete this data"));
        QVERIFY(app.problem().isEmpty());
        QCOMPARE(list->total(), 3);
        QVERIFY(list->details().isEmpty());
        QVERIFY(!rows(list).join(u' ').contains(QStringLiteral("Rare")));
    }

    void myDataStaysWhenItCantBeDeleted()
    {
        QTemporaryDir folder;
        make(folder, {{QStringLiteral("Often"), 6}});
        AppModel app(folder.path());
        app.showMyData();
        const QStringList before = rows(app.myDataList());
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            app.askToDelete(QStringLiteral("id-Often"));
            app.deleteData(QStringLiteral("delete this data"));
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        app.closeProblem();
        QCOMPARE(rows(app.myDataList()), before);
    }

    void logListIsNewestFirst()
    {
        QTemporaryDir folder;
        QList<std::pair<QString, int>> medications{{QStringLiteral("zold"), 90}, {QStringLiteral("None"), 0}};
        for (int i = 1; i <= 14; ++i)
            medications.append({QStringLiteral("Drug %1").arg(i, 2, 10, QLatin1Char('0')), 20 + i});
        make(folder, medications);
        AppModel app(folder.path());
        app.log()->setClock([] { return QDateTime(QDate(2024, 11, 7), QTime(8, 5)); }); // one day after the last dose
        app.openProject(QStringLiteral("one"));
        app.showLog();
        LogList *list = app.logList();
        QCOMPARE(list->total(), 17);
        QCOMPARE(rows(list).mid(0, 3), (QStringList{QStringLiteral("Drug 14: yesterday"), QStringLiteral("Drug 13: Tuesday"),
                                                    QStringLiteral("Drug 12: Monday")}));
        QCOMPARE(rows(list).size(), 12); // ten, the one for more, and the archived ones
        QCOMPARE(rows(list).last(), QStringLiteral("+ Archived in Apple Health: 1"));

        // All of it folds where there is little room, and a search still finds everything.
        list->setFolds(true);
        QCOMPARE(rows(list), QStringList{QStringLiteral("+ Everything you track: 16")});
        list->setSearch(QStringLiteral("old"));
        QCOMPARE(rows(list), (QStringList{QStringLiteral("Archived in Apple Health: 1"), QStringLiteral("  zold: Jan 2025")}));
        list->setSearch(QStringLiteral("nothing like it"));
        QCOMPARE(list->found(), 0);
        list->setSearch({});
        list->toggle(QStringLiteral("all"));
        QCOMPARE(rows(list)[1], QStringLiteral("  Drug 14: yesterday"));

        // What was just logged comes first, and something never logged comes last.
        for (const QVariant &thing : app.log()->things()) {
            if (thing.toMap()[QStringLiteral("name")] == QStringLiteral("Mood"))
                QVERIFY(app.log()->log(thing.toMap()[QStringLiteral("key")].toString(), QStringLiteral("Neutral")));
        }
        QCOMPARE(rows(list)[1], QStringLiteral("  Mood: today"));
        app.showLog(); // another visit starts like the first
        QCOMPARE(rows(list), QStringList{QStringLiteral("+ Everything you track: 16")});
    }

    void mostUsedMedicationsTakeOneTap()
    {
        QTemporaryDir folder;
        QList<std::pair<QString, int>> medications{{QStringLiteral("zold"), 90}, {QStringLiteral("None"), 0}};
        for (int i = 1; i <= 12; ++i)
            medications.append({QStringLiteral("Drug %1").arg(i, 2, 10, QLatin1Char('0')), 2 * (i / 2)});
        make(folder, medications);
        AppModel app(folder.path());
        app.openProject(QStringLiteral("one"));
        app.showLog();
        QStringList taps;
        for (const QVariant &thing : app.log()->things()) {
            if (thing.toMap()[QStringLiteral("oneTap")].toBool())
                taps.append(thing.toMap()[QStringLiteral("name")].toString().right(2));
        }
        taps.sort();
        QCOMPARE(taps.join(u' '), QStringLiteral("04 06 07 08 09 10 11 12")); // of two alike, the first
    }
};

QTEST_GUILESS_MAIN(TestDataList)
#include "test_datalist.moc"
