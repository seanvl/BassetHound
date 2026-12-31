// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "healthfile.h"

#include "convert.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace basset;

namespace {
HealthRecords::Moment moment(const QJsonValue &time)
{
    const QDateTime when = QDateTime::fromString(time.toString(), Qt::ISODate);
    return {when.toMSecsSinceEpoch(), when.offsetFromUtc() / 60};
}

class HealthFile : public HealthReader
{
public:
    explicit HealthFile(const QString &path) : m_path(path) {}

    void start(Kinds kinds) override
    {
        QFile file(m_path);
        if (!file.open(QIODevice::ReadOnly)) {
            emit finished({}, file.errorString());
            return;
        }
        const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
        const auto rows = [&json](bool wanted, const char *name) {
            return wanted ? json[QLatin1String(name)].toArray() : QJsonArray();
        };
        HealthRecords records;
        records.today = fromQt(QDate::fromString(json[QStringLiteral("today")].toString(), Qt::ISODate));
        for (const QJsonValue &mood : rows(kinds.mood, "moods"))
            records.moods.push_back({moment(mood[0]), mood[1].toDouble(), mood[2].toBool()});
        for (const QJsonValue &part : rows(kinds.sleep, "sleep"))
            records.sleep.push_back({moment(part[0]), moment(part[1])});
        for (const QJsonValue &day : rows(kinds.steps, "steps"))
            records.steps.push_back({fromQt(QDate::fromString(day[0].toString(), Qt::ISODate)), day[1].toDouble()});
        for (const QJsonValue &dose : rows(kinds.medications, "doses"))
            records.doses.push_back({moment(dose[0]), dose[1].toString().toStdString(), dose[2].toDouble(1), dose[3].toBool()});
        emit finished(records, {});
    }

private:
    QString m_path;
};
}

std::unique_ptr<HealthReader> healthFromFile(const QString &path)
{
    return std::make_unique<HealthFile>(path);
}
