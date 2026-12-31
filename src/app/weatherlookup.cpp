// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "weatherlookup.h"

#include "convert.h"

#include <QCoreApplication>
#include <QNetworkReply>

static constexpr int PatienceMs = 60 * 1000; // without anything arriving

WeatherLookup::WeatherLookup(QObject *parent)
    : QObject(parent)
{
}

WeatherLookup::~WeatherLookup()
{
    stop();
}

void WeatherLookup::start(const QString &project, basset::Place place, basset::DayRange days)
{
    const QString query = toQt(basset::nasaQuery(place, days));
    if (isBusy() && project == m_project && query == m_query)
        return;
    stop();
    m_project = project;
    m_query = query;
    m_place = basset::roughly(place);
    m_days = days;

    QUrl url = m_address;
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setTransferTimeout(PatienceMs);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BassetHound"));
    // Without this, Qt adds the languages the user has set.
    request.setRawHeader("Accept-Language", "en");
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply.data()] { read(reply); });
}

void WeatherLookup::stop()
{
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply.clear();
}

void WeatherLookup::read(QNetworkReply *reply)
{
    m_reply.clear();
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Result result{m_project, {}, {}};
    if (reply->error() == QNetworkReply::NoError) {
        const QByteArray body = reply->readAll();
        result.weather = basset::readNasa({body.constData(), size_t(body.size())});
        if (result.weather) {
            result.weather->place = m_place;
            result.weather->days = m_days;
        } else {
            result.error = tr("NASA's answer could not be read. Try again later.");
        }
    } else if (status == 429) {
        result.error = tr("NASA is getting too many requests right now. Wait a few minutes, then try again.");
    } else if (status != 0) {
        result.error = tr("NASA's weather service answered with an error (%1). It may be down for a "
                          "while, so try again later.").arg(status);
    } else {
        result.error = tr("NASA could not be reached. Check your internet connection, then try again.");
    }
    emit finished(result);
}
