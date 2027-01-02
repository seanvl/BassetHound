// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Logging by hand, and correcting what was logged.

#include "convert.h"
#include "helpers.h"
#include "store.h"

#include <QTest>
#include <QTimeZone>

using namespace basset;

static QVariant of(const QVariantMap &map, const char *name)
{
    return map[QLatin1String(name)];
}

// Those of the data set that is listed, newest first.
static QVariantList entriesOf(const AppModel &app)
{
    const LogModel &log = *const_cast<AppModel &>(app).log();
    QVariantList list;
    for (size_t place = log.listedSet() ? log.listedSet()->records.size() : 0; place-- > 0;)
        list.append(log.listedEntry(int(place)));
    return list;
}

class TestLog : public QObject
{
    Q_OBJECT

    // A clock that stands still, at 8:05 on the last day of 2025.
    static void stopClock(AppModel &app, int minutes = 0)
    {
        app.log()->setClock([minutes] { return QDateTime(QDate(2025, 12, 31), QTime(8, 5, 30)).addSecs(minutes * 60); });
    }
    static QVariantMap thing(AppModel &app, const QString &name)
    {
        for (const QVariant &one : app.log()->things()) {
            if (of(one.toMap(), "name") == name)
                return one.toMap();
        }
        return {};
    }
    static QString keyOf(AppModel &app, const QString &name) { return of(thing(app, name), "key").toString(); }

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }

    void oneTapStartsAProject()
    {
        QTemporaryDir folder;
        {
            AppModel app(folder.path());
            stopClock(app);
            app.createProject(QStringLiteral("Me"));
            app.showLog();
            QCOMPARE(app.page(), QStringLiteral("log"));
            QCOMPARE(app.log()->date(), QStringLiteral("12/31/2025"));
            QCOMPARE(LogModel::answersFor(QStringLiteral("My mood"))[0], QStringLiteral("Happy"));
            QCOMPARE(LogModel::answersFor(QStringLiteral("Coffee"))[0], QStringLiteral("Yes"));

            // What is missing is said, and nothing is made.
            QVERIFY(!app.log()->create({}, QStringLiteral("yesno"), {}, QStringLiteral("yes")));
            QVERIFY(!app.log()->newNameError().isEmpty());
            QVERIFY(!app.log()->create(QStringLiteral("Sleep"), QStringLiteral("number"), QStringLiteral("h"), QStringLiteral("lots")));
            QVERIFY(!app.log()->newValueError().isEmpty());
            QVERIFY(!app.hasData());

            QVERIFY(app.log()->create(QStringLiteral(" Mood "), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
            QVERIFY(app.log()->create(QStringLiteral("Sleep"), QStringLiteral("number"), QStringLiteral("h"), QStringLiteral("7.5")));
            QVERIFY(app.log()->create(QStringLiteral("Diary"), QStringLiteral("note"), {}, QStringLiteral("A walk,\nthen rain")));
            QVERIFY(!app.log()->create(QStringLiteral("mood"), QStringLiteral("yesno"), {}, QStringLiteral("no"))); // taken
        }
        // All of it is there after starting again.
        AppModel app(folder.path());
        stopClock(app);
        app.openProject(of(app.projects()[0].toMap(), "id").toString());
        QCOMPARE(app.measureName(), QStringLiteral("Mood")); // what was started first
        QVERIFY(app.asYesNo()); // a yes or no opens as one
        QCOMPARE(app.layers().size(), 1); // Sleep. A note is not drawn.
        QCOMPARE(app.mainMeasure()->records.size(), size_t(1));
        QCOMPARE(app.mainMeasure()->records[0].text, std::string("yes"));
        QCOMPARE(app.mainMeasure()->records[0].when.toString(), std::string("2025-12-31T08:05:00.000"));
        QCOMPARE(of(thing(app, QStringLiteral("Mood")), "last").toString().section(u',', 0, 0), QStringLiteral("Last: Happy"));
        app.setAsYesNo(false);
        QVERIFY(!app.asYesNo());
    }

    // A mood from Apple Health, with an entry that was logged here as happy or not.
    // What is logged here goes to the health app too, once the user turns that on.
    void healthMoodsAreSaved()
    {
        struct Writer : HealthWriter
        {
            void ask() override { ++asks; }
            void change(const std::vector<Mood> &some, const std::vector<std::string> &ids) override
            {
                moods = some;
                gone = ids;
                ++changes;
            }
            std::vector<Mood> moods;
            std::vector<std::string> gone;
            int asks = 0;
            int changes = 0;
        };
        struct Reader : HealthReader
        {
            void start(Kinds) override {}
        };
        const QString mood = QStringLiteral("d");
        QTemporaryDir folder;
        saveIn(folder, R"({"id":"p","name":"Mine","main":"d","layers":[],"dataSets":[
            {"id":"d","name":"Mood","unit":"","kind":"mood","combine":"average","low":-1,"high":1,"decimalComma":false,
             "source":"Apple Health","column":"Mood","records":[["2025-12-01T20:00:00.000","0.5"]]}]})");
        HealthRecords there;
        there.today = Day(20453);
        there.moods = {{{QDateTime(QDate(2025, 12, 1), QTime(20, 0), QTimeZone::utc()).toMSecsSinceEpoch(), 0}, 0.5, false}};
        QString first;
        {
            AppModel app(folder.path());
            stopClock(app);
            QVERIFY(!app.healthSaver()->available());
            auto made = std::make_unique<Writer>();
            Writer *writer = made.get();
            app.healthSaver()->setWriter(std::move(made));
            app.openProject(QStringLiteral("p"));
            const auto from = [&](int row) {
                app.showEntries(mood);
                return of(entriesOf(app)[row].toMap(), "from").toString();
            };

            // Off at first, and it stays off when the user says no.
            QVERIFY(of(thing(app, QStringLiteral("Mood")), "savable").toBool());
            QVERIFY(app.log()->log(mood, QStringLiteral("Neutral")));
            QCOMPARE(from(0), QStringLiteral("Only in this app"));
            app.healthSaver()->setOn(true);
            QCOMPARE(writer->asks, 1);
            // Health may never answer. The user hears of it, and can try again.
            app.healthSaver()->setPatience(std::chrono::milliseconds(1));
            app.healthSaver()->setOn(false); // does nothing while it asks
            QVERIFY(app.healthSaver()->asking());
            emit writer->asked(false, {});
            app.healthSaver()->setOn(true);
            QTRY_VERIFY(!app.healthSaver()->asking());
            QVERIFY(app.healthSaver()->problem().contains(QStringLiteral("not answered")));
            emit writer->asked(false, {});
            QVERIFY(!app.healthSaver()->on() && !app.healthSaver()->problem().isEmpty());
            app.healthSaver()->setOn(true);
            emit writer->asked(true, {});
            QVERIFY(app.healthSaver()->on() && app.healthSaver()->problem().isEmpty());
            QCOMPARE(writer->changes, 0); // what was logged before stays here
            QVERIFY(!of(thing(app, QStringLiteral("Mood")), "warns").toBool());

            stopClock(app, 10);
            QVERIFY(app.log()->log(mood, QStringLiteral("Pleasant")));
            QCOMPARE(writer->changes, 1);
            QCOMPARE(writer->moods.size(), size_t(1));
            QCOMPARE(writer->moods[0].value, 2 / 3.0);
            QVERIFY(!writer->moods[0].wholeDay);
            QCOMPARE(writer->moods[0].when.utc, QDateTime(QDate(2025, 12, 31), QTime(8, 15)).toMSecsSinceEpoch());
            QCOMPARE(from(0), QStringLiteral("Not in Apple Health yet"));
            QTRY_VERIFY(app.healthSaver()->problem().contains(QStringLiteral("has not answered")));
            // A failure is said, and the entry stays. It goes again with the next one.
            emit writer->finished(false, QStringLiteral("Locked"));
            QVERIFY(app.healthSaver()->problem().contains(QStringLiteral("Locked")));
            stopClock(app, 20);
            QVERIFY(app.log()->log(mood, QStringLiteral("Unpleasant")));
            QCOMPARE(writer->moods.size(), size_t(2));
            const std::vector<HealthWriter::Mood> sent = writer->moods;

            emit writer->finished(true, {});
            QVERIFY(app.healthSaver()->problem().isEmpty());
            first = toQt(sent[0].id);
        }
        // It is still so when the app starts again.
        AppModel app(folder.path());
        stopClock(app, 30);
        auto made = std::make_unique<Writer>();
        Writer *writer = made.get();
        app.healthSaver()->setWriter(std::move(made));
        app.openProject(QStringLiteral("p"));
        QVERIFY(app.healthSaver()->on());
        const auto &records = [&]() -> const std::vector<Record> & { return app.mainMeasure()->records; };
        QCOMPARE(records().size(), size_t(4));
        const auto isPlace = [&](const QString &id) {
            for (size_t i = 0; i < records().size(); ++i) {
                if (records()[i].health && toQt(records()[i].health->id) == id)
                    return int(i);
            }
            return -1;
        };
        const int place = isPlace(first);
        QVERIFY(place > 0);
        QCOMPARE(app.healthSaver()->ids().size(), size_t(2));

        // The health app gives them back with their ids. They are known, and no question.
        auto reader = std::make_unique<Reader>();
        Reader *health = reader.get();
        app.setHealth(std::move(reader));
        for (const Record &record : records()) {
            if (record.health)
                there.moods.push_back({{record.when.day.number() * 86'400'000LL + record.when.milliseconds, 0}, 0.66, false, record.health->id});
        }
        app.checkHealth();
        emit health->finished(there, {});
        QCOMPARE(app.page(), QStringLiteral("check"));
        QVERIFY(app.check()->nothingNew());

        // One that was deleted there is a question, and stays if the user wants that.
        const auto deletedThere = there.moods[1].id;
        there.moods.erase(there.moods.begin() + 1);
        app.showChart();
        app.checkHealth();
        emit health->finished(there, {});
        QCOMPARE(app.check()->unanswered(), 1);
        app.check()->answer(0, false);
        app.finishCheck();
        QCOMPARE(records().size(), size_t(4));
        QCOMPARE(isPlace(toQt(deletedThere)), -1);
        QCOMPARE(app.healthSaver()->ids().size(), size_t(1) + 1); // it may still have it, and is told to leave it out
        QCOMPARE(writer->gone.size(), size_t(1));
        emit writer->finished(true, {});
        QCOMPARE(app.healthSaver()->ids().size(), size_t(1));

        // A correction goes there as a new version, and a deletion takes it out.
        const QString second = toQt(there.moods[1].id);
        app.showEntries(mood);
        QVariantMap entry = app.log()->entry(isPlace(second));
        QVERIFY(app.log()->correct(isPlace(second), entry[QStringLiteral("date")].toString(), entry[QStringLiteral("time")].toString(),
                                   QStringLiteral("Very Pleasant")).isEmpty());
        QCOMPARE(writer->moods.size(), size_t(1));
        QCOMPARE(toQt(writer->moods[0].id), second);
        QVERIFY(writer->moods[0].version > 1);
        QCOMPARE(writer->moods[0].value, 1.0);
        // Deleted before the answer came: that is done next.
        app.log()->remove(isPlace(second));
        emit writer->finished(true, {});
        QCOMPARE(writer->gone, std::vector<std::string>{second.toStdString()});
        QVERIFY(writer->moods.empty());
        emit writer->finished(true, {});
        QVERIFY(app.healthSaver()->ids().empty());

        // Taking back an entry takes it out there too.
        const int changes = writer->changes;
        QVERIFY(app.log()->log(mood, QStringLiteral("Pleasant")));
        emit writer->finished(true, {});
        app.log()->undo();
        QCOMPARE(writer->changes, changes + 2);
        QCOMPARE(writer->gone.size(), size_t(1));
        emit writer->finished(true, {});

        // Off means that nothing more goes there.
        app.healthSaver()->setOn(false);
        QVERIFY(app.log()->log(mood, QStringLiteral("Pleasant")));
        QCOMPARE(writer->changes, changes + 2);
        app.showEntries(mood);
        QCOMPARE(of(entriesOf(app)[0].toMap(), "from").toString(), QStringLiteral("Only in this app"));
    }

    void healthMoodKeepsItsScale()
    {
        const QByteArray old = R"({"id":"p","name":"Mine","main":"d","layers":[],"dataSets":[
            {"id":"d","name":"Mood","unit":"","kind":"mood","asYesNo":true,"combine":"average","low":-1,"high":1,"decimalComma":false,
             "source":"Apple Health","column":"Mood","records":[["2025-12-01T20:00:00.000","0.5"],["2025-12-02T20:00:00.000","-0.4"],
             ["2025-12-03T08:00:00.000","yes","here"]]}]})";
        QTemporaryDir folder;
        saveIn(folder, old);
        AppModel app(folder.path());
        stopClock(app);
        app.openProject(QStringLiteral("p"));
        const auto days = [&] { return daily(app.mainMeasure()->records, app.measureReading()).size(); };
        QVERIFY(app.asYesNo());
        QVERIFY(app.measureReading().kind == Kind::Mood);
        QCOMPARE(days(), size_t(2)); // the answer has no level, and gets none

        // There and back, as often as the user likes.
        for (const bool yesNo : {false, true, false, true}) {
            app.editData();
            app.tidy()->columns()->setAsYesNo(0, yesNo);
            QVERIFY(app.finishTidy());
            QCOMPARE(app.asYesNo(), yesNo);
            QCOMPARE(days(), size_t(2));
            QCOMPARE(app.mainMeasure()->records[0].text, std::string("0.5"));
        }

        // Entries are on the same seven levels, with a reminder that can be turned off for good.
        QVariantMap mood = thing(app, QStringLiteral("Mood"));
        QCOMPARE(of(mood, "way").toString(), QStringLiteral("levels"));
        QVERIFY(of(mood, "ways").toList().size() < 3);
        QVERIFY(of(mood, "warns").toBool());
        app.log()->setReminds(QStringLiteral("Apple Health"), false);
        QVERIFY(!of(thing(app, QStringLiteral("Mood")), "warns").toBool());
        QVERIFY(app.log()->log(QStringLiteral("d"), QStringLiteral("Pleasant")));

        app.showEntries(QStringLiteral("d"));
        const auto entry = [&](int row, const char *name) { return of(entriesOf(app)[row].toMap(), name).toString(); };
        QCOMPARE(entry(0, "from"), QStringLiteral("Only in this app"));
        QCOMPARE(entry(1, "from"), QStringLiteral("Logged here as yes or no"));
        QCOMPARE(entry(1, "value"), QStringLiteral("Happy"));
        QCOMPARE(entry(2, "from"), QStringLiteral("Apple Health"));
        QCOMPARE(entry(2, "value"), QStringLiteral("Slightly Unpleasant"));

        // Saving without a change keeps the exact mood, and only the user gives an answer a level.
        const QVariantMap exact = app.log()->entry(1);
        QVERIFY(app.log()->correct(1, of(exact, "date").toString(), of(exact, "time").toString(), of(exact, "value").toString()).isEmpty());
        QCOMPARE(app.mainMeasure()->records[1].text, std::string("-0.4"));
        const QVariantMap answer = app.log()->entry(2);
        QVERIFY(of(answer, "lacksLevel").toBool());
        QVERIFY(app.log()->correct(2, of(answer, "date").toString(), of(answer, "time").toString(), QStringLiteral("Very Pleasant")).isEmpty());
        QCOMPARE(days(), size_t(4));
        QCOMPARE(app.mainMeasure()->replaced[0].text, std::string("yes"));

        // Adding from the entries goes back there, and all of it is there after a restart.
        app.logInto(QStringLiteral("d"));
        QVERIFY(app.log()->fromEntries() && app.page() == QStringLiteral("log"));
        AppModel again(folder.path());
        again.openProject(QStringLiteral("p"));
        QVERIFY(!of(thing(again, QStringLiteral("Mood")), "warns").toBool());
        again.showEntries(QStringLiteral("d"));
        QCOMPARE(of(entriesOf(again)[0].toMap(), "from").toString(), QStringLiteral("Only in this app"));
        QCOMPARE(of(entriesOf(again)[3].toMap(), "from").toString(), QStringLiteral("Apple Health"));
    }

    void countsAndOneTapItems()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        QVERIFY(app.log()->create(QStringLiteral("Stretching"), QStringLiteral("count"), {}, QStringLiteral("1")));
        const QString key = keyOf(app, QStringLiteral("Stretching"));
        QVERIFY(app.log()->log(key, QStringLiteral("1"))); // in the same minute, and still one more
        QVERIFY(app.log()->conflict().isEmpty());
        QCOMPARE(of(thing(app, QStringLiteral("Stretching")), "today").toString(), QStringLiteral("2 times today"));
        QCOMPARE(daily(app.mainMeasure()->records, app.measureReading()).begin()->second, 2.0);
        app.log()->undo();
        QCOMPARE(app.mainMeasure()->records.size(), size_t(1));

        app.log()->create(QStringLiteral("Slept well"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        const auto isTap = [&](const char *name) { return of(thing(app, QLatin1String(name)), "oneTap").toBool(); };
        QVERIFY(isTap("Stretching") && isTap("Slept well"));
        app.log()->setOneTap(key, false);
        QVERIFY(!isTap("Stretching") && isTap("Slept well"));
        app.log()->create(QStringLiteral("Coffee"), QStringLiteral("yesno"), {}, QStringLiteral("no"));
        QVERIFY(isTap("Coffee")); // there is room
        AppModel again(folder.path());
        stopClock(again);
        again.openProject(of(again.projects()[0].toMap(), "id").toString());
        QVERIFY(!of(thing(again, QStringLiteral("Stretching")), "oneTap").toBool());
        QCOMPARE(of(thing(again, QStringLiteral("Stretching")), "way").toString(), QStringLiteral("count"));
    }

    void spansOfDates()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        const Day today = fromQt(QDate(2026, 3, 10));
        app.log()->setClock([] { return QDateTime(QDate(2026, 3, 10), QTime(8, 5)); });
        app.showLog();
        app.log()->create(QStringLiteral("Mood"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        const auto save = [&](const char *key, const char *name, const char *first, const char *last) {
            return app.log()->logSpan(QLatin1String(key), QLatin1String(name), QLatin1String(first), QLatin1String(last));
        };
        QVERIFY(!save("", "", "2026-03-05", "2026-03-01"));
        QVERIFY(!app.log()->newNameError().isEmpty());
        QVERIFY(app.log()->spanErrors().contains(QStringLiteral("last")));
        QVERIFY(!save("", "Mood", "2026-03-01", "2026-03-05")); // there is one already
        QVERIFY(!save("", "Trip", "2026-03-01", "2026-04-01")); // not yet
        QVERIFY(save("", "Trip", "2026-03-01", "2026-03-05"));
        QCOMPARE(app.log()->saved()[QStringLiteral("text")].toString(), QStringLiteral("Trip. Saved: Mar 1, 2026 to Mar 5, 2026."));
        QCOMPARE(app.measureName(), QStringLiteral("Mood"));

        // It is on the chart, with a figure for every day.
        QCOMPARE(app.shownLayers().size(), size_t(1));
        const auto layer = app.layer(app.shownLayers()[0], Day(today.number() - 9), today);
        QCOMPARE(layer->values.size(), size_t(10));
        QCOMPARE(layer->values.at(Day(today.number() - 5)), 1.0);
        QCOMPARE(layer->values.at(today), 0.0);

        // One that is still going, and its end.
        const QByteArray key = keyOf(app, QStringLiteral("Trip")).toUtf8();
        QVERIFY(save(key.constData(), "", "2026-03-08", ""));
        QCOMPARE(app.layer(app.shownLayers()[0], today, today)->values.at(today), 1.0);
        QCOMPARE(of(thing(app, QStringLiteral("Trip")), "openSince").toString(), QStringLiteral("Mar 8, 2026"));
        QVERIFY(!save(key.constData(), "", "", "2026-03-07"));
        QVERIFY(save(key.constData(), "", "", "2026-03-09"));
        QCOMPARE(of(thing(app, QStringLiteral("Trip")), "openSince").toString(), QString());
        QCOMPARE(app.layer(app.shownLayers()[0], today, today)->values.at(today), 0.0);
        app.log()->undo();
        QCOMPARE(of(thing(app, QStringLiteral("Trip")), "openSince").toString(), QStringLiteral("Mar 8, 2026"));

        // Correcting and deleting work as for any entry.
        app.showEntries(QString::fromUtf8(key));
        QCOMPARE(of(entriesOf(app)[0].toMap(), "value").toString(), QStringLiteral("3 days"));
        const QVariantMap entry = app.log()->entry(0);
        QCOMPARE(of(entry, "way").toString(), QStringLiteral("span"));
        QVERIFY(app.log()->correct(0, QStringLiteral("2026-03-09"), QStringLiteral("2026-03-02"), {}).contains(QStringLiteral("time")));
        QVERIFY(app.log()->correct(0, of(entry, "date").toString(), QStringLiteral("2026-03-02"), {}).isEmpty());
        QCOMPARE(of(entriesOf(app)[1].toMap(), "when").toString(), QStringLiteral("Mar 1, 2026 to Mar 2, 2026"));
        app.log()->remove(1);
        QCOMPARE(entriesOf(app).size(), 1);
    }

    void notMedication()
    {
        const QByteArray saved = R"({"id":"p","name":"Mine","main":"m","layers":["data:b","data:a"],"dataSets":[
            {"id":"m","name":"Mood","unit":"","kind":"mood","combine":"average","low":-1,"high":1,"decimalComma":false,"records":[["2026-03-01","0.5"]]},
            {"id":"a","name":"Stretch pill","unit":"","kind":"medication","combine":"average","low":-1,"high":1,
             "decimalComma":false,"source":"Apple Health","column":"Stretch pill",
             "records":[["2026-03-01T08:00:00.000","taken"],["2026-03-01T18:00:00.000","taken"],["2026-03-02T08:00:00.000","skipped"]]},
            {"id":"b","name":"Stretching","unit":"","kind":"yes-no","combine":"last","low":-1,"high":1,"decimalComma":false,
             "records":[["2026-03-03","yes"]]}]})";
        QTemporaryDir folder;
        saveIn(folder, saved);
        AppModel app(folder.path());
        app.openProject(QStringLiteral("p"));
        app.log()->setOneTap(QStringLiteral("b"), true);
        app.editData();
        app.tidy()->columns()->setName(0, QStringLiteral("My mood")); // not saved yet
        const QString a = QStringLiteral("a");
        QVERIFY(app.sameName(a, QStringLiteral("Stretch pill")).isEmpty());
        QVERIFY(!app.countDoses(a, {}, -1).isEmpty());
        QVERIFY(!app.countDoses(a, QStringLiteral("Mood"), 1).isEmpty());
        QCOMPARE(of(app.sameName(a, QStringLiteral("stretching")), "text").toString(),
                 QStringLiteral("You also log Stretching here: 3 from Apple Health, and 1 logged here. Put them together?"));
        QVERIFY(!app.countDoses(a, QStringLiteral("Stretching"), -1).isEmpty());
        QCOMPARE(app.countDoses(a, QStringLiteral("Stretching"), 1), QString());
        QCOMPARE(app.shownLayers(), std::vector<ChartItem>{std::string("a")});
        const auto figures = [&] {
            return app.layer(std::string("a"), fromQt(QDate(2026, 3, 1)), fromQt(QDate(2026, 3, 3)))->values;
        };
        QCOMPARE(figures().at(fromQt(QDate(2026, 3, 1))), 2.0);
        QCOMPARE(figures().at(fromQt(QDate(2026, 3, 2))), 0.0);
        QCOMPARE(figures().at(fromQt(QDate(2026, 3, 3))), 1.0);
        QCOMPARE(app.tidy()->columns()->rowCount(), 2);
        QCOMPARE(app.tidy()->columns()->index(0).data(ColumnsModel::NameRole).toString(), QStringLiteral("My mood"));
        QVERIFY(app.tidy()->columns()->index(1).data(ColumnsModel::WasMedicationRole).toBool());
        QVERIFY(of(thing(app, QStringLiteral("Stretching")), "oneTap").toBool());
        QVERIFY(app.finishTidy());

        app.editData();
        app.makeMedication(a);
        QVERIFY(!app.tidy()->columns()->index(1).data(ColumnsModel::WasMedicationRole).toBool());
        QCOMPARE(app.layer(std::string("a"), fromQt(QDate(2026, 3, 1)), fromQt(QDate(2026, 3, 3)))->course.days.size(), size_t(3));
    }

    void daysWithoutAnEntryCanBeNone()
    {
        // Something counted that came in as a medication, and something that was only ever a yes.
        QByteArray counted;
        QByteArray yes;
        QByteArray moods;
        for (int day = 1; day <= 28; ++day) {
            const QByteArray date = "\"2026-02-" + QByteArray::number(day).rightJustified(2, '0');
            moods += (day > 1 ? "," : "") + QByteArray("[") + date + "\",\"" + (day % 3 ? "0.5" : "-0.5") + "\"]";
            if (day % 3 == 0 || day < 2)
                continue;
            counted += (counted.isEmpty() ? "[" : ",[") + date + "T08:00:00.000\",\"taken\"]";
            yes += (yes.isEmpty() ? "[" : ",[") + date + "\",\"yes\"]";
        }
        const QByteArray saved = R"({"id":"p","name":"Mine","main":"m","layers":["data:a","data:b"],"dataSets":[
            {"id":"m","name":"Mood","unit":"","kind":"mood","combine":"average","low":-1,"high":1,"decimalComma":false,"records":[)" + moods + R"(]},
            {"id":"a","name":"Stretching","unit":"","kind":"number","entry":"count","combine":"total","low":-1,"high":1,
             "decimalComma":false,"source":"Apple Health","column":"Stretching","records":[)" + counted + R"(]},
            {"id":"b","name":"Walk","unit":"","kind":"yes-no","combine":"last","low":-1,"high":1,"decimalComma":false,
             "records":[)" + yes + "]}]}";
        QTemporaryDir folder;
        saveIn(folder, saved);
        const Day third = fromQt(QDate(2026, 2, 3));
        {
            AppModel app(folder.path());
            app.openProject(QStringLiteral("p"));
            app.editData();
            ColumnsModel &columns = *app.tidy()->columns();
            const auto emptyDays = [&](const char *name) {
                return columns.index(rowNamed(&columns, QString::fromLatin1(name))).data(ColumnsModel::EmptyDaysRole).toInt();
            };
            QCOMPARE(emptyDays("Mood"), 0);
            QCOMPARE(emptyDays("Stretching"), 9); // not the day before the first one
            QCOMPARE(emptyDays("Walk"), 9);
            const auto rowOf = [&](size_t i) { app.setAsYesNo(true); return app.yesNo()->rows()[i].days; };
            for (const size_t i : {1, 2})
                QCOMPARE(rowOf(i).size(), size_t(18)); // until the user says so
            for (const char *name : {"Stretching", "Walk"})
                columns.setUnmarked(rowNamed(&columns, QString::fromLatin1(name)), int(Unmarked::Skipped));
            QVERIFY(app.saveData());
            QCOMPARE(emptyDays("Walk"), 9); // the question stays
            for (const size_t i : {1, 2}) {
                QCOMPARE(rowOf(i).size(), size_t(27));
                QCOMPARE(rowOf(i).at(third), false);
                QCOMPARE(rowOf(i).count(fromQt(QDate(2026, 2, 1))), size_t(0));
            }
        }
        AppModel app(folder.path()); // after the app was closed
        app.openProject(QStringLiteral("p"));
        const auto days = [&] { return app.layer(std::string("a"), fromQt(QDate(2026, 2, 1)), fromQt(QDate(2026, 2, 28)))->values; };
        QCOMPARE(days().at(third), 0.0);
        QVERIFY(app.layerAnswer(QStringLiteral("data:a"), 0)[QStringLiteral("how")].toString()
                    .contains(QStringLiteral("there was no Stretching on days without an entry")));
        const auto answer = [&](Unmarked as) {
            app.editData();
            app.tidy()->columns()->setUnmarked(rowNamed(app.tidy()->columns(), QStringLiteral("Stretching")), int(as));
            app.saveData();
        };
        // When it can't be saved, everything stays as it was.
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            answer(Unmarked::Unknown);
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        app.closeProblem();
        QCOMPARE(days().size(), size_t(27));
        answer(Unmarked::Unknown); // and the user can take it back
        QCOMPARE(days().size(), size_t(18));
    }

    void undoAndConflicts()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        app.log()->create(QStringLiteral("Mood"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        app.log()->undo();
        QVERIFY(!app.hasData()); // it was made for that entry
        app.log()->create(QStringLiteral("Mood"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        const QString key = keyOf(app, QStringLiteral("Mood"));
        const auto records = [&]() -> const std::vector<Record> & { return app.mainMeasure()->records; };

        QVERIFY(app.log()->log(key, QStringLiteral("yes"))); // the same again changes nothing
        QCOMPARE(records().size(), size_t(1));
        QVERIFY(!of(thing(app, QStringLiteral("Mood")), "canUndo").toBool());

        QVERIFY(!app.log()->log(key, QStringLiteral("no"))); // at the same minute
        QCOMPARE(of(app.log()->conflict(), "old").toString(), QStringLiteral("Happy"));
        app.log()->settle(false);
        QVERIFY(app.log()->conflict().isEmpty());
        QCOMPARE(records()[0].text, std::string("yes"));
        app.log()->log(key, QStringLiteral("no"));
        app.log()->settle(true);
        QCOMPARE(records().size(), size_t(1));
        QCOMPARE(records()[0].text, std::string("no"));
        QCOMPARE(app.mainMeasure()->replaced[0].text, std::string("yes")); // kept in the file
        app.log()->undo();
        QCOMPARE(records()[0].text, std::string("yes"));
        QVERIFY(app.mainMeasure()->replaced.empty());

        stopClock(app, 10);
        QVERIFY(app.log()->log(key, QStringLiteral("no")));
        QCOMPARE(records().size(), size_t(2));
    }

    void amountsAddUp()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        LogModel &log = *app.log();
        QVERIFY(LogModel::addsUp(QStringLiteral("Coffee"), {}) && LogModel::addsUp(QStringLiteral("Pages"), {}));
        QVERIFY(!LogModel::addsUp(QStringLiteral("Weight"), {}) && !LogModel::addsUp(QStringLiteral("Me"), QStringLiteral("kg")));

        // Three times one coffee is three, also twice in the same minute.
        QVERIFY(log.create(QStringLiteral("Coffee"), QStringLiteral("number"), {}, QStringLiteral("1"), true));
        const QString key = keyOf(app, QStringLiteral("Coffee"));
        const auto today = [&] { return app.measureSeries(1).values[0].value(); };
        QVERIFY(!log.log(key, QStringLiteral("1")));
        QVERIFY(of(log.conflict(), "adds").toBool());
        QCOMPARE(of(log.conflict(), "together").toString(), QStringLiteral("2"));
        log.addToDay();
        stopClock(app, 10);
        QVERIFY(log.log(key, QStringLiteral("1")));
        QVERIFY(of(thing(app, QStringLiteral("Coffee")), "saved").toString().endsWith(QStringLiteral("adds up to 3.")));
        QCOMPARE(today(), 3.0);

        // A figure for the whole day can replace all of them, and that can be taken back.
        log.setWhen(QStringLiteral("12/31/2025"), {});
        QVERIFY(!log.log(key, QStringLiteral("5")));
        QCOMPARE(of(log.conflict(), "old").toString(), QStringLiteral("3"));
        log.settle(true);
        QCOMPARE(today(), 5.0);
        QCOMPARE(app.mainMeasure()->replaced.size(), size_t(3));
        log.undo();
        QCOMPARE(today(), 3.0);
        QCOMPARE(app.mainMeasure()->records.size(), size_t(3));
        QVERIFY(app.mainMeasure()->replaced.empty());

        // Something measured is averaged, and never asks to be added.
        log.useNow();
        QVERIFY(log.create(QStringLiteral("Weight"), QStringLiteral("number"), QStringLiteral("kg"), QStringLiteral("70")));
        QVERIFY(!log.log(keyOf(app, QStringLiteral("Weight")), QStringLiteral("72")));
        QVERIFY(!of(log.conflict(), "adds").toBool());
    }

    // Steps logged next to a total from before, which an older app averaged.
    void addingToATotal()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.importFile(write("Date,Steps\n2025-12-30,7000\n2025-12-31,8000\n"));
        app.tidy()->columns()->setCombine(0, int(Combine::Average));
        QVERIFY(app.finishTidy());
        app.showLog();
        LogModel &log = *app.log();
        const QString key = keyOf(app, QStringLiteral("Steps"));
        QVERIFY(!log.log(key, QStringLiteral("500")));
        QCOMPARE(of(log.conflict(), "old").toString(), QStringLiteral("8,000"));
        QCOMPARE(of(log.conflict(), "together").toString(), QStringLiteral("8,500"));
        log.settle(false);
        QCOMPARE(app.measureSeries(1).values[0].value(), 8000.0);
        log.log(key, QStringLiteral("500"));
        log.addToDay();
        QCOMPARE(app.measureSeries(1).values[0].value(), 8500.0);
        log.undo();
        QCOMPARE(app.measureSeries(1).values[0].value(), 8000.0);
        QVERIFY(app.mainMeasure()->reading.combine == Combine::Average); // as it was
        log.log(key, QStringLiteral("500"));
        log.settle(true);
        QCOMPARE(app.measureSeries(1).values[0].value(), 500.0);
        QCOMPARE(app.mainMeasure()->replaced[0].text, std::string("8000"));
    }

    void anyEarlierTime()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        app.log()->create(QStringLiteral("Coffee"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        const QString key = keyOf(app, QStringLiteral("Coffee"));
        LogModel &log = *app.log();

        log.setWhen(QStringLiteral("12/30/2025"), {});
        QVERIFY(log.log(key, QStringLiteral("no")));
        QCOMPARE(app.mainMeasure()->records[0].when.toString(), std::string("2025-12-30"));
        log.setWhen(QStringLiteral("Dec 29, 2025"), QStringLiteral("9:30 PM"));
        QVERIFY(log.log(key, QStringLiteral("no")));
        QCOMPARE(app.mainMeasure()->records[0].when.toString(), std::string("2025-12-29T21:30:00.000"));

        for (const auto &[date, time] : {std::pair("soon", ""), std::pair("2/30/2025", ""), std::pair("1/1/2026", "")}) {
            log.setWhen(QLatin1String(date), QLatin1String(time));
            QVERIFY(!log.dateError().isEmpty());
            QCOMPARE(log.date(), QLatin1String(date)); // what was typed stays
            QVERIFY(!log.log(key, QStringLiteral("no")));
        }
        for (const char *time : {"noonish", "9:30 PM"}) { // the second has not come yet
            log.setWhen(QStringLiteral("12/31/2025"), QLatin1String(time));
            QVERIFY(!log.timeError().isEmpty());
        }
        QCOMPARE(app.mainMeasure()->records.size(), size_t(3));
        log.useNow();
        QVERIFY(log.timeError().isEmpty() && log.isNow());
    }

    // Mood goes from happy or not to a scale and back, with everything as it was logged.
    void detailCanBeAdded()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        LogModel &log = *app.log();
        log.create(QStringLiteral("Mood"), QStringLiteral("yesno"), {}, QStringLiteral("no"));
        const QString key = keyOf(app, QStringLiteral("Mood"));
        QCOMPARE(of(thing(app, QStringLiteral("Mood")), "ways").toList().size(), 3);
        log.setWay(key, QStringLiteral("scale"));
        QCOMPARE(of(thing(app, QStringLiteral("Mood")), "options").toStringList().size(), 10);
        log.setWhen(QStringLiteral("12/30/2025"), {});
        QVERIFY(!log.log(key, QStringLiteral("11")));
        QVERIFY(!of(thing(app, QStringLiteral("Mood")), "error").toString().isEmpty());
        QVERIFY(log.log(key, QStringLiteral("9")));
        app.setAsYesNo(true);
        QCOMPARE(app.yesNo()->rows()[0].days.size(), size_t(2)); // both kinds count
        log.setWay(key, QStringLiteral("levels"));
        QVERIFY(log.list(key));
        QCOMPARE(of(entriesOf(app)[0].toMap(), "value").toString(), QStringLiteral("Not happy"));
        log.setWay(key, QStringLiteral("yesno"));
        QCOMPARE(app.mainMeasure()->records[0].text, std::string("9"));
        QVERIFY(app.yesNo()->rows()[0].days.begin()->second);

        log.setWhen(QStringLiteral("12/29/2025"), {});
        log.create(QStringLiteral("Walk"), QStringLiteral("yesno"), {}, QStringLiteral("yes"));
        QCOMPARE(of(thing(app, QStringLiteral("Walk")), "ways").toList().size(), 2); // no levels of mood
    }

    void entriesCanBeCorrected()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.importFile(write("Date,Weight (kg)\n2025-12-01 07:30:15,71.50\n2025-12-02,72\n"));
        QVERIFY(app.finishTidy());
        LogModel &log = *app.log();
        QVERIFY(log.list(keyOf(app, QStringLiteral("Weight"))));
        QCOMPARE(entriesOf(app).size(), 2);
        const auto first = [&] { return app.mainMeasure()->records[0]; };

        // Saving without a change leaves the seconds and the way it was written.
        QVariantMap entry = log.entry(0);
        QVERIFY(log.correct(0, of(entry, "date").toString(), of(entry, "time").toString(), QStringLiteral("71.50")).isEmpty());
        QVERIFY(app.mainMeasure()->replaced.empty());
        QVERIFY(log.correct(0, of(entry, "date").toString(), of(entry, "time").toString(), QStringLiteral("70")).isEmpty());
        QCOMPARE(first().text, std::string("70"));
        QCOMPARE(first().when.toString(), std::string("2025-12-01T07:30:15.000"));
        QCOMPARE(app.mainMeasure()->replaced[0].text, std::string("71.50"));

        const QVariantMap errors = log.correct(0, QStringLiteral("?"), QString(), QStringLiteral("heavy"));
        QVERIFY(errors.contains(QStringLiteral("date")) && errors.contains(QStringLiteral("value")));
        QVERIFY(log.correct(0, QStringLiteral("12/2/2025"), {}, QStringLiteral("70")).contains(QStringLiteral("time"))); // taken
        QCOMPARE(app.mainMeasure()->records.size(), size_t(2));
        log.remove(0);
        QCOMPARE(app.mainMeasure()->records.size(), size_t(1));
        QCOMPARE(app.mainMeasure()->replaced.size(), size_t(2));
        log.remove(0); // the last one
        QCOMPARE(entriesOf(app).size(), 0);
        QVERIFY(app.hasData());
        QVERIFY(app.measureSeries(0).values.empty());
        app.editData(); // an empty data set can still be shown and saved
        QVERIFY(app.finishTidy());
    }

    // A file with a decimal comma keeps it for what is added by hand.
    void typedLikeTheFile()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.importFile(write("Date;Sleep\n2025-12-01;7,5\n2025-12-02;6,25\n2025-12-03;8,5\n"));
        QVERIFY(app.finishTidy());
        QVERIFY(app.log()->log(keyOf(app, QStringLiteral("Sleep")), QStringLiteral("7.25")));
        QCOMPARE(app.mainMeasure()->records.back().text, std::string("7,25"));
        QCOMPARE(app.measureSeries(1).values[0].value(), 7.25);
    }

    void manyAnswersStartWithTheUsualOnes()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        QByteArray text("Date,Mood,Activity\n");
        const QList<QByteArray> some{"Yoga", "Chess", "Judo", "Golf", "Polo", "Darts", "Rugby", "Walk"};
        QDate day(2025, 1, 1);
        const auto add = [&](const QByteArray &word) {
            text += day.toString(Qt::ISODate).toLatin1() + ',' + QByteArray::number(day.day() % 9 + 1) + ',' + word + '\n';
            day = day.addDays(1);
        };
        for (int round = 0; round < 4; ++round) {
            for (const QByteArray &word : some)
                add(word);
        }
        for (int i = 0; i < 3; ++i)
            add("Walk");
        add("Rugby");
        add("Judo");
        add("Judo");
        app.importFile(write(text));
        QVERIFY(app.finishTidy());
        // Eight fit on buttons, in the order in which they came.
        QCOMPARE(of(thing(app, QStringLiteral("Activity")), "usual").toInt(), 0);
        QCOMPARE(of(thing(app, QStringLiteral("Activity")), "options").toStringList().first(), QStringLiteral("Yoga"));

        app.showLog();
        for (const char *word : {"Archery", "Zumba", "Bowling", "Karate", "Squash"}) // thirteen, and none is dropped
            QVERIFY(app.log()->log(keyOf(app, QStringLiteral("Activity")), QLatin1String(word)) || !app.log()->conflict().isEmpty());
        const int count = int(of(thing(app, QStringLiteral("Activity")), "options").toStringList().size());
        QVERIFY(count > 8);
        QCOMPARE(of(thing(app, QStringLiteral("Activity")), "usual").toInt(), 3);
        const QStringList options = of(thing(app, QStringLiteral("Activity")), "options").toStringList();
        QCOMPARE(options.mid(0, 3), (QStringList{QStringLiteral("Walk"), QStringLiteral("Judo"), QStringLiteral("Rugby")}));
        QStringList others = options.mid(3);
        others.sort();
        QCOMPARE(options.mid(3), others);
        QVERIFY(options.contains(QStringLiteral("Yoga"))); // not used for long
    }

    void timeStaysForOneVisit()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        LogModel &log = *app.log();
        QCOMPARE(log.whenText(), QStringLiteral("Now, Dec 31 at 8:05\u202f""AM").replace(QChar(0x202f), QLocale().toString(QTime(8, 5), QLocale::ShortFormat).at(4)));
        QVERIFY(log.create(QStringLiteral("Coffee"), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
        const QString key = keyOf(app, QStringLiteral("Coffee"));
        log.setWhen(QStringLiteral("12/30/2024"), {});
        QCOMPARE(log.whenText(), QStringLiteral("Dec 30, 2024, whole day"));
        log.setShowing(key);
        QVERIFY(log.log(key, QStringLiteral("no")));
        log.setShowing({});
        QVERIFY(!log.isNow()); // the next one may be for that day too
        log.setWhen(QStringLiteral("soon"), {});
        QCOMPARE(log.whenText(), QStringLiteral("Check the date"));
        QVERIFY(!log.log(key, QStringLiteral("yes")));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(2));
        app.showLog();
        QVERIFY(log.isNow());
    }

    void saysWhenAnEntryCantBeSaved()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.showLog();
        QVERIFY(app.log()->create(QStringLiteral("Coffee"), QStringLiteral("yesno"), {}, QStringLiteral("yes")));
        stopClock(app, 5);
        const QString key = keyOf(app, QStringLiteral("Coffee"));
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        bool isLogged = true;
        other->change([&] { // nobody else can write in the meantime
            isLogged = app.log()->log(key, QStringLiteral("no"));
            return true;
        });
        QVERIFY(!isLogged);
        QVERIFY(!app.problem().isEmpty());
        QVERIFY(!app.log()->saved()[QStringLiteral("text")].toString().contains(QStringLiteral("No")));
        QCOMPARE(app.mainMeasure()->records.size(), size_t(1));
        app.closeProblem();
        QVERIFY(app.log()->log(key, QStringLiteral("no"))); // and then it works
        QCOMPARE(app.mainMeasure()->records.size(), size_t(2));
    }

    // The rows as the screen shows them: a heading with what it counts, or the days next to each other.
    static QStringList rowsOf(AppModel &app)
    {
        QStringList rows;
        const EntryList &list = *app.entryList();
        for (int i = 0; i < list.rowCount(); ++i) {
            const auto text = [&](int role) { return list.index(i).data(role).toString(); };
            const QStringList cells = list.index(i).data(EntryList::CellsRole).toStringList();
            QStringList days;
            for (int cell = EntryList::DayText; cell < cells.size(); cell += EntryList::CellCount)
                days.append(cells[cell]);
            const QString fold = text(EntryList::FoldRole) == QStringLiteral("open") ? QStringLiteral("- ") : QStringLiteral("+ ");
            rows.append(QString(list.index(i).data(EntryList::LevelRole).toInt(), u' ')
                        + (cells.isEmpty() ? fold + text(EntryList::NameRole) + u' ' + text(EntryList::CountRole) : days.join(u'|')));
        }
        return rows;
    }
    static void openEntries(AppModel &app, const QByteArray &rows)
    {
        stopClock(app);
        app.createProject(QStringLiteral("Me"));
        app.importFile(write("Date,Weight (kg)\n" + rows));
        QVERIFY(app.finishTidy());
        app.showEntries(keyOf(app, QStringLiteral("Weight")));
        QCOMPARE(app.page(), QStringLiteral("entries"));
    }
    // One for every so many days, up to the end of 2025.
    static QByteArray weights(int count, int days)
    {
        QByteArray text;
        for (int i = count - 1; i >= 0; --i)
            text += QDate(2025, 12, 31).addDays(-i * days).toString(Qt::ISODate).toLatin1() + ",7" + QByteArray::number(i % 10) + '\n';
        return text;
    }

    void entriesAreBelowTheirMonths()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        openEntries(app, weights(5, 20));
        QCOMPARE(rowsOf(app), (QStringList{QStringLiteral("- December 2 entries"), QStringLiteral("Wed 31"), QStringLiteral("Thu 11"),
                                          QStringLiteral("- November 2 entries"), QStringLiteral("Fri 21"), QStringLiteral("Sat 1"),
                                          QStringLiteral("- October 1 entry"), QStringLiteral("Sun 12")}));
        QCOMPARE(app.entryList()->about(), QStringLiteral("5 entries from test.csv, newest first"));
        QCOMPARE(app.entryList()->years().size(), 1);
        // Down first, and then to the right.
        app.entryList()->setColumns(2);
        QCOMPARE(rowsOf(app)[1], QStringLiteral("Wed 31|Thu 11"));
        app.entryList()->setColumns(0); // makes no sense
        QCOMPARE(app.entryList()->columns(), 2);
        // Deleting the only one of a month takes its heading away.
        app.log()->remove(0);
        QVERIFY(!rowsOf(app).join(u' ').contains(QStringLiteral("October")));
        QCOMPARE(app.entryList()->total(), 4);
    }

    void twoYearsWithinTwelveMonths()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        openEntries(app, "2024-12-30,70\n2025-01-02,71\n");
        QCOMPARE(rowsOf(app), (QStringList{QStringLiteral("- January 2025 1 entry"), QStringLiteral("Thu 2"),
                                          QStringLiteral("- December 2024 1 entry"), QStringLiteral("Mon 30")}));
    }

    void yearsAndDecades()
    {
        {
            QTemporaryDir folder;
            AppModel app(folder.path());
            openEntries(app, weights(60, 10)); // about 20 months
            const QStringList rows = rowsOf(app);
            QCOMPARE(rows[0], QStringLiteral("- 2025 37 entries"));
            QCOMPARE(rows[1], QStringLiteral(" - December 4"));
            QCOMPARE(rows.last(), QStringLiteral("+ 2024 23 entries"));
            QVERIFY(rows.contains(QStringLiteral(" + January 3"))); // enough are open before it
            QVERIFY(!app.entryList()->hasDecades());
        }
        QTemporaryDir folder;
        AppModel app(folder.path());
        openEntries(app, weights(160, 30)); // about 13 years
        QVERIFY(app.entryList()->hasDecades());
        QCOMPARE(rowsOf(app)[0].left(7), QStringLiteral("- 2020s"));
        QCOMPARE(rowsOf(app)[1].left(7), QStringLiteral(" - 2025"));
        QCOMPARE(rowsOf(app).last().left(7), QStringLiteral("+ 2010s"));

        // Going to a month opens all that it is in, and only once.
        const int row = app.entryList()->goTo(2015, 5);
        QVERIFY(row > 0);
        QCOMPARE(rowsOf(app)[row].left(7), QStringLiteral("  - May"));
        QVERIFY(rowsOf(app).filter(QStringLiteral(" - 2015")).size() == 1);
        QCOMPARE(app.entryList()->goTo(2015, 5), row);
        QCOMPARE(app.entryList()->goTo(2030, 1), -1);
        QCOMPARE(app.entryList()->goTo(2015, 13), -1);
        int sum = 0;
        for (const QVariant &year : app.entryList()->years())
            sum += of(year.toMap(), "count").toInt();
        QCOMPARE(sum, 160);
        // Another visit starts like the first.
        app.showEntries(keyOf(app, QStringLiteral("Weight")));
        QCOMPARE(rowsOf(app).last().left(7), QStringLiteral("+ 2010s"));
    }

    void entriesStayWhenTheyCantBeSaved()
    {
        QTemporaryDir folder;
        AppModel app(folder.path());
        openEntries(app, weights(5, 20));
        const QStringList before = rowsOf(app);
        Store::Problem problem;
        const auto other = Store::open((folder.path() + QStringLiteral("/my-data/my-data.db")).toStdString(), problem);
        QVERIFY(bool(other));
        other->change([&] { // nobody else can write in the meantime
            app.log()->remove(4);
            return true;
        });
        QVERIFY(!app.problem().isEmpty());
        QCOMPARE(rowsOf(app), before);
        app.closeProblem();
        app.log()->remove(4);
        QCOMPARE(app.entryList()->total(), 4);
        for (int place = 3; place >= 0; --place)
            app.log()->remove(place);
        QVERIFY(rowsOf(app).isEmpty());
        QVERIFY(app.entryList()->years().isEmpty());
        QCOMPARE(app.entryList()->goTo(2025, 12), -1);
    }
};

QTEST_GUILESS_MAIN(TestLog)
#include "test_log.moc"
