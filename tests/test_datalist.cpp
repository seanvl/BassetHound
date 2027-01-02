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
    static QStringList rows(AppModel &app)
    {
        QStringList list;
        const DataList *data = app.dataList();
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
                set.records.push_back({When{Day(20000 + i)}, kind == Kind::Mood ? "0.5" : "10 mg"});
            project.dataSets.push_back(set);
        };
        add(QStringLiteral("Mood"), Kind::Mood, 3);
        for (const auto &[name, records] : medications)
            add(name, Kind::Medication, records);
        if (!ProjectStore(folder.path()).save(project).isEmpty())
            qFatal("This project can't be saved");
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
};

QTEST_GUILESS_MAIN(TestDataList)
#include "test_datalist.moc"
