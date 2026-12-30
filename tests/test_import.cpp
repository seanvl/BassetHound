// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "importer.h"
#include "project.h"

#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTest>

static ImportDraft readFile(const QByteArray &bytes, FileError *error = nullptr)
{
    FileError ignored;
    return ImportDraft::read(bytes, QStringLiteral("test.csv"), error ? error : &ignored);
}

class TestImport : public QObject
{
    Q_OBJECT

private slots:
    void csvSplitsQuotedText()
    {
        const auto table = readCsv(QStringLiteral(
            "Date,Note\r\n2026-01-01,\"a, \"\"b\"\"\nsecond line\"\r\n\r\n2026-01-02, c \n,\n"));
        QCOMPARE(table.names, QStringList({"Date", "Note"}));
        QCOMPARE(table.rows.size(), 2); // blank lines and rows without anything are left out
        QCOMPARE(table.rows[0].cells[1], QStringLiteral("a, \"b\"\nsecond line"));
        QCOMPARE(table.rows[0].line, 2);
        QCOMPARE(table.rows[1].line, 5);
        QCOMPARE(table.rows[1].cells[1], QStringLiteral("c"));
    }

    void csvFindsSeparator_data()
    {
        QTest::addColumn<QString>("text");
        QTest::newRow("comma") << "a,b\n1,2";
        QTest::newRow("semicolon") << "a;b\n1;2";
        QTest::newRow("tab") << "a\tb\n1\t2";
        QTest::newRow("bar") << "a|b\n1|2";
        QTest::newRow("comma inside quotes") << "\"a,,,\";b\n1;2";
    }
    void csvFindsSeparator()
    {
        QFETCH(QString, text);
        const auto table = readCsv(text);
        QCOMPARE(table.names.size(), 2);
        QCOMPARE(table.rows[0].cells, QStringList({"1", "2"}));
    }

    void decodesText()
    {
        const QString word = QStringLiteral("caf\u00e9");
        QCOMPARE(decodeText(word.toUtf8()), word);
        QCOMPARE(decodeText("\xef\xbb\xbf" + word.toUtf8()), word);
        QCOMPARE(decodeText(word.toLatin1()), word);
        QCOMPARE(decodeText(QByteArray("\xff\xfe""a\0b\0", 6)), QStringLiteral("ab"));
    }

    void dates_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected"); // blank if it can't be read
        QTest::newRow("iso") << "2026-05-06" << "2026-05-06";
        QTest::newRow("iso with time") << "2026-05-06T09:30" << "2026-05-06T09:30:00.000";
        QTest::newRow("space and seconds") << "2026-05-06 21:30:15" << "2026-05-06T21:30:15.000";
        QTest::newRow("offset is local") << "2026-05-06T23:30:00-06:00" << "2026-05-06T23:30:00.000";
        QTest::newRow("Z changes to the zone") << "2026-05-06T01:30:00Z" << "2026-05-05T20:30:00.000";
        QTest::newRow("fraction") << "2026-05-06T09:30:00.123456" << "2026-05-06T09:30:00.123";
        QTest::newRow("slashes") << "5/6/2026" << "2026-05-06";
        QTest::newRow("short year") << "5/6/26" << "2026-05-06";
        QTest::newRow("evening") << "5/6/2026 9:30 PM" << "2026-05-06T21:30:00.000";
        QTest::newRow("midnight") << "5/6/2026, 12:05 am" << "2026-05-06T00:05:00.000";
        QTest::newRow("dots are day first") << "6.5.2026" << "2026-05-06";
        QTest::newRow("month name") << "May 6, 2026" << "2026-05-06";
        QTest::newRow("weekday") << "Wednesday, May 6th, 2026" << "2026-05-06";
        QTest::newRow("day and month name") << "6 September 2026" << "2026-09-06";
        QTest::newRow("dashes") << "06-May-2026" << "2026-05-06";
        QTest::newRow("leap day") << "2024-02-29" << "2024-02-29";
        QTest::newRow("words") << "yesterday" << "";
        QTest::newRow("number") << "20260506" << "";
        QTest::newRow("no year") << "May 6" << "";
        QTest::newRow("no such month") << "Foo 6, 2026" << "";
        QTest::newRow("trailing words") << "2026-05-06 or so" << "";
    }
    void dates()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        const auto reading = readWhen(text, DateOrder::MonthFirst, QTimeZone(-5 * 3600));
        QCOMPARE(reading.result == WhenReading::Read ? reading.when.toString() : QString(), expected);
        if (!expected.isEmpty())
            QVERIFY(When::fromString(expected) == reading.when);
    }

    void datesThatDoNotExist()
    {
        for (const char *text : {"2026-02-30", "Feb 30, 2026", "13/13/2026", "2026-05-06 25:00"})
            QCOMPARE(readWhen(QLatin1String(text), DateOrder::MonthFirst).result,
                     WhenReading::NotARealDate);
    }

    void dateOrderComesFromTheWholeFile()
    {
        auto draft = readFile("Date,Mood\n03/04/2026,5\n25/04/2026,6\n");
        QVERIFY(draft.dateOrder() == DateOrder::DayFirst);
        QVERIFY(draft.exampleDate().isEmpty());
        QCOMPARE(draft.dataSets()[0].records[0].when.day, QDate(2026, 4, 3));

        draft = readFile("Date,Mood\n03/03/2026,4\n03/04/2026,5\n05/04/2026,6\n");
        QVERIFY(!draft.dateOrder());
        QCOMPARE(draft.exampleDate(), QStringLiteral("03/04/2026"));

        // One date that goes against the rest is a mistake in that row.
        draft = readFile("Date,Mood\n25/04/2026,6\n26/04/2026,6\n04/27/2026,6\n");
        const auto problems = draft.check();
        QCOMPARE(problems.size(), 1);
        QCOMPARE(problems[0].line, 4);
    }

    void numbers_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("comma");
        QTest::addColumn<double>("expected"); // -999 if it is not a number
        QTest::newRow("plain") << "7.5" << false << 7.5;
        QTest::newRow("negative") << "-0.25" << false << -0.25;
        QTest::newRow("typographic minus") << QStringLiteral("\u22123") << false << -3.0;
        QTest::newRow("thousands") << "1,234,567.5" << false << 1234567.5;
        QTest::newRow("odd grouping") << "12,34" << false << -999.0;
        QTest::newRow("decimal comma") << "7,5" << true << 7.5;
        QTest::newRow("decimal comma, thousands") << "1.234,5" << true << 1234.5;
        QTest::newRow("point in a comma file") << "7.5" << true << 7.5;
        QTest::newRow("words") << "n/a" << false << -999.0;
        QTest::newRow("nan") << "nan" << false << -999.0;
        QTest::newRow("too large") << "1e999" << false << -999.0;
        QTest::newRow("hex") << "0x10" << false << -999.0;
    }
    void numbers()
    {
        QFETCH(QString, text);
        QFETCH(bool, comma);
        QFETCH(double, expected);
        Reading reading;
        reading.decimalComma = comma;
        QCOMPARE(reading.number(text).value_or(-999), expected);
    }

    void moodScale()
    {
        Reading reading;
        reading.low = 1;
        reading.high = 10;
        QCOMPARE(*reading.mood(QStringLiteral("1")), -1.0);
        QCOMPARE(*reading.mood(QStringLiteral("5.5")), 0.0);
        QCOMPARE(*reading.mood(QStringLiteral("10")), 1.0);
        QVERIFY(!reading.mood(QStringLiteral("11")));
        // A name lands on its own level.
        for (int level = -3; level <= 3; ++level)
            QCOMPARE(moodLevel(*reading.mood(moodLevelName(level))), level);
    }

    void guessesColumns()
    {
        const auto draft = readFile(
            "Date,Mood,Weight (kg),win,room,Comment,steps,feeling,Blank\n"
            "2026-01-01,5,70.1,y,Front,one,100,Pleasant,\n"
            "2026-01-02,6,70.2,n,Back,two,200,Neutral,\n"
            "2026-01-03,7,70.3,n,Front,three,300,,\n"
            "2026-01-04,8,70.4,y,Back,,400,Very Pleasant,\n");
        QCOMPARE(draft.dateColumn, 0);
        const QList<Kind> kinds{Kind::Mood, Kind::Number, Kind::YesNo, Kind::Category, Kind::Note,
                                Kind::Number, Kind::Mood};
        for (int i = 0; i < kinds.size(); ++i)
            QCOMPARE(int(draft.readings[i + 1].kind), int(kinds[i]));
        QCOMPARE(draft.readings[1].low, 1.0);
        QCOMPARE(draft.readings[1].high, 10.0);
        QCOMPARE(draft.readings[2].name, QStringLiteral("Weight"));
        QCOMPARE(draft.readings[2].unit, QStringLiteral("kg"));
        QCOMPARE(int(draft.readings[6].combine), int(Combine::Total));
        QCOMPARE(draft.columnNames.size(), 9); // named, though nothing is in it
        QCOMPARE(int(draft.readings[8].kind), int(Kind::LeaveOut));
        QVERIFY(draft.check().isEmpty());
        QCOMPARE(draft.dataSets().size(), 7);
    }

    void separateTimeColumn()
    {
        const auto draft = readFile("Date,Time,Mood\n2026-01-01,9:00 PM,4\n2026-01-01,8:00 AM,8\n"
                                    "2026-01-02,,6\n");
        QCOMPARE(draft.timeColumn, 1);
        QVERIFY(draft.check().isEmpty());
        const auto sets = draft.dataSets();
        QCOMPARE(sets.size(), 1);
        QCOMPARE(sets[0].records[0].when.time, QTime(8, 0)); // sorted by time
        QVERIFY(!sets[0].records[2].when.time.isValid());
    }

    void badFiles_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<QString>("says");
        QTest::newRow("empty") << QByteArray("  \n") << "empty";
        QTest::newRow("only names") << QByteArray("Date,Mood\n") << "no records";
        QTest::newRow("no names") << QByteArray("2026-01-01,5\n2026-01-02,6\n") << "not column names";
        QTest::newRow("no dates") << QByteArray("Name,Mood\nA,5\nB,6\n") << "holds dates";
        QTest::newRow("only dates") << QByteArray("Date\n2026-01-01\n") << "nothing else";
        QTest::newRow("open quote") << QByteArray("Date,Note\n2026-01-01,\"oops\n2026-01-02,a\n")
                                    << "Line 2 has a quotation mark";
        QTest::newRow("Excel") << QByteArray("PK\x03\x04zip") << "spreadsheet";
        QTest::newRow("PDF") << QByteArray("%PDF-1.7") << "PDF";
        QTest::newRow("JSON") << QByteArray("[{\"a\": 1}]") << "JSON";
        QTest::newRow("binary") << QByteArray("a\0b,c", 5) << "not a text file";
    }
    void badFiles()
    {
        QFETCH(QByteArray, bytes);
        QFETCH(QString, says);
        FileError error;
        readFile(bytes, &error);
        QVERIFY2(error.title.contains(says), qPrintable(error.title));
        QVERIFY(!error.fix.isEmpty());
    }

    void findsEveryBadRow()
    {
        const auto draft = readFile("Date,Steps,Walk\n"
                                    "2026-01-01,100,yes\n"
                                    ",100,yes\n"            // 3: no date
                                    "2026-02-30,100,yes\n"  // 4: not a real date
                                    "soon,100,yes\n"        // 5: unreadable
                                    "2026-01-05,100\n"      // 6: too few
                                    "2026-01-06,1,yes,no\n" // 7: too many
                                    "2026-01-07,lots,yes\n" // 8: not a number
                                    "2026-01-08,8,maybe\n"  // 9: not yes or no
                                    "2026-01-01,200,yes\n"  // 10: conflicts with line 2
                                    "2026-01-01,100,yes\n"  // the same again is fine
                                    "2026-01-12,,\n");      // blanks are gaps
        QList<int> lines;
        for (const Problem &problem : draft.check()) {
            lines.append(problem.line);
            QVERIFY(!problem.fix.isEmpty());
            QVERIFY(!problem.title.contains(QStringLiteral("lots")));
        }
        QCOMPARE(lines, QList<int>({3, 4, 5, 6, 7, 8, 9, 10}));
    }

    void combinesDays()
    {
        auto draft = readFile("Date,Value\n2026-01-01 08:00,2\n2026-01-01 20:00,6\n2026-01-03 09:00,5\n");
        const auto on = [&](Combine combine) {
            draft.readings[1].combine = combine;
            return draft.dataSets()[0].daily();
        };
        QCOMPARE(on(Combine::Average).values.size(), 3);
        QVERIFY(!on(Combine::Average).values[1]); // a gap stays a gap
        QCOMPARE(*on(Combine::Average).values[0], 4.0);
        QCOMPARE(*on(Combine::Total).values[0], 8.0);
        QCOMPARE(*on(Combine::First).values[0], 2.0);
        QCOMPARE(*on(Combine::Last).values[0], 6.0);
        QCOMPARE(*on(Combine::Highest).values[0], 6.0);
        QCOMPARE(*on(Combine::Lowest).values[0], 2.0);
    }

    void projectsAreSaved()
    {
        QTemporaryDir folder;
        const ProjectStore store(folder.filePath(QStringLiteral("new/place")));
        Project project{newId(), QStringLiteral("Caf\u00e9"), {}, QDateTime::currentDateTime(),
                        readFile("Date,Mood,Note\n2026-01-01 08:00,5,\"a, b\"\n2026-01-02,,c\n").dataSets()};
        project.mainSet = project.dataSets[0].id;
        QCOMPARE(store.save(project), QString());

        int unreadable = -1;
        const auto loaded = store.loadAll(&unreadable);
        QCOMPARE(unreadable, 0);
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded[0].name, project.name);
        QCOMPARE(loaded[0].mainMeasure()->id, project.mainSet);
        for (int i = 0; i < project.dataSets.size(); ++i)
            QCOMPARE(loaded[0].dataSets[i].toJson(), project.dataSets[i].toJson());

        // A file from a newer app is counted and left alone.
        QFile newer(folder.filePath(QStringLiteral("new/place/projects/x.json")));
        QVERIFY(newer.open(QIODevice::WriteOnly));
        newer.write("{\"format\": 99, \"id\": \"x\"}");
        newer.close();
        QCOMPARE(store.loadAll(&unreadable).size(), 1);
        QCOMPARE(unreadable, 1);

        QCOMPARE(store.remove(project.id), QString());
        QCOMPARE(store.loadAll().size(), 0);
        QVERIFY(newer.exists());
    }

    void largeFileIsQuick()
    {
        QByteArray bytes("Date,Mood,Value\n");
        const QDateTime start(QDate(2020, 1, 1), QTime(0, 0), Qt::UTC);
        for (int i = 0; i < 100000; ++i)
            bytes += start.addSecs(i * 600LL).toString(QStringLiteral("yyyy-MM-dd HH:mm")).toLatin1()
                + ',' + QByteArray::number(i % 10 + 1) + ',' + QByteArray::number(i * 0.5) + '\n';
        QElapsedTimer timer;
        timer.start();
        const auto draft = readFile(bytes);
        QVERIFY(draft.check().isEmpty());
        QCOMPARE(draft.dataSets()[1].daily().values.size(), 695);
        qInfo("100,000 rows took %lld ms", timer.elapsed());
        QVERIFY(timer.elapsed() < 5000); // Q1 in the requirements
    }
};

QTEST_APPLESS_MAIN(TestImport)
#include "test_import.moc"
