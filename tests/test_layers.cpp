// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Daylight and weather on the chart.

#include "convert.h"
#include "helpers.h"
#include "layertext.h"

#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <algorithm>
#include <cmath>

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

class TestLayers : public QObject
{
    Q_OBJECT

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
        const int mood = rowNamed(app.tidy()->columns(), QStringLiteral("Mood"));
        app.deleteDataSet(app.tidy()->columns()->index(mood).data(ColumnsModel::KeyRole).toString());
        QVERIFY(shows(app, Layer::Daylight));
        QVERIFY(app.measureName() != QStringLiteral("Mood"));
        QVERIFY(!sentence(app).isEmpty());
        QVERIFY(!sentence(app).contains(QStringLiteral("mood")));

        // With nothing left there is no answer, and the city stays for the next file.
        while (app.tidy()->columns()->rowCount())
            app.deleteDataSet(app.tidy()->columns()->index(0).data(ColumnsModel::KeyRole).toString());
        QVERIFY(app.layerAnswer(QStringLiteral("daylight"), 0).isEmpty());
        AppModel again(folder.path());
        again.openProject(again.projects()[0].toMap()[QStringLiteral("id")].toString());
        QCOMPARE(again.cityName(), QStringLiteral("Oslo, Norway"));
        again.importFile(write("Date,Mood\n2026-02-01,7\n"));
        QVERIFY(again.finishTidy());
        QCOMPARE(again.layerAnswer(QStringLiteral("daylight"), 0)[QStringLiteral("verdict")].toString(),
                 QStringLiteral("Not enough data"));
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
        QCOMPARE(LayerText::figure(Layer::Temperature, 41), QStringLiteral("41 \u00b0F"));
        QLocale::setDefault(QLocale(QLocale::NorwegianBokmal, QLocale::Norway));
        QCOMPARE(LayerText::figure(Layer::Temperature, 5), QStringLiteral("5,0 \u00b0C"));
        QLocale::setDefault(before);
    }
};

QTEST_GUILESS_MAIN(TestLayers)
#include "test_layers.moc"
