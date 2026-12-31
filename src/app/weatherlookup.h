// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "weather.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>

class QNetworkReply;

// Asks NASA POWER for the weather, one request at a time. It sends a rounded
// place and the first and last day, and nothing else about the user.
class WeatherLookup : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        QString project; // the id it was asked for
        std::optional<basset::Weather> weather;
        QString error; // what to tell the user when there is no weather
    };

    explicit WeatherLookup(QObject *parent = nullptr);
    ~WeatherLookup() override;

    void setAddress(const QUrl &address) { m_address = address; }
    bool isBusy() const { return !m_reply.isNull(); }
    // Drops an earlier question, unless it is the same one.
    void start(const QString &project, basset::Place place, basset::DayRange days);
    void stop();

signals:
    void finished(const WeatherLookup::Result &result);

private:
    void read(QNetworkReply *reply);

    QUrl m_address{QStringLiteral("https://power.larc.nasa.gov/api/temporal/daily/point")};
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QString m_project;
    QString m_query;
    basset::Place m_place;
    basset::DayRange m_days;
};
