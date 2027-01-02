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
#include <QSaveFile>
#include <QTimeZone>

#include <algorithm>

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
            records.moods.push_back({moment(mood[0]), mood[1].toDouble(), mood[2].toBool(), mood[3].toString().toStdString()});
        for (const QJsonValue &part : rows(kinds.sleep, "sleep"))
            records.sleep.push_back({moment(part[0]), moment(part[1]), part[2].toString(QStringLiteral("asleep")).toStdString()});
        for (const QJsonValue &day : rows(kinds.steps, "steps"))
            records.steps.push_back({fromQt(QDate::fromString(day[0].toString(), Qt::ISODate)), day[1].toDouble()});
        for (const QJsonValue &hour : rows(kinds.steps, "stepHours"))
            records.stepHours.push_back({moment(hour[0]), hour[1].toDouble()});
        for (const QJsonValue &dose : rows(kinds.medications, "doses"))
            records.doses.push_back({moment(dose[0]), dose[1].toString().toStdString(), dose[2].toDouble(1), dose[3].toBool(),
                                     dose[4].isString() ? std::optional(moment(dose[4])) : std::nullopt, dose[5].toBool()});
        for (const QJsonValue &planned : rows(kinds.medications, "planned"))
            records.planned.push_back({moment(planned[0]), planned[1].toString().toStdString()});
        for (const QJsonValue &medication : rows(kinds.medications, "medications"))
            records.medications.push_back({medication[0].toString().toStdString(), medication[1].toBool()});
        records.plansKnown = !kinds.medications || json[QStringLiteral("plansKnown")].toBool(true);
        emit finished(records, {});
    }

private:
    QString m_path;
};

class HealthToFile : public HealthWriter
{
public:
    explicit HealthToFile(const QString &path) : m_path(path) {}

    void ask() override { emit asked(true, {}); }

    void change(const std::vector<Mood> &moods, const std::vector<std::string> &gone) override
    {
        QFile file(m_path);
        QJsonObject json;
        if (file.open(QIODevice::ReadOnly))
            json = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        QJsonArray rows;
        for (const QJsonValue &row : json[QStringLiteral("moods")].toArray()) {
            const std::string id = row[3].toString().toStdString();
            const bool isOld = std::find(gone.begin(), gone.end(), id) != gone.end()
                || std::any_of(moods.begin(), moods.end(), [&](const Mood &mood) { return mood.id == id; });
            if (!isOld)
                rows.append(row);
        }
        for (const Mood &mood : moods) {
            const QDateTime when = QDateTime::fromMSecsSinceEpoch(mood.when.utc, QTimeZone(mood.when.offset * 60));
            rows.append(QJsonArray{when.toString(Qt::ISODateWithMs), mood.value, mood.wholeDay, toQt(mood.id)});
        }
        json[QStringLiteral("moods")] = rows;
        QSaveFile out(m_path);
        const QByteArray text = QJsonDocument(json).toJson(QJsonDocument::Compact);
        const bool done = out.open(QIODevice::WriteOnly) && out.write(text) == text.size() && out.commit();
        emit finished(done, done ? QString() : out.errorString());
    }

private:
    QString m_path;
};
}

std::unique_ptr<HealthWriter> healthToFile(const QString &path)
{
    return std::make_unique<HealthToFile>(path);
}

std::unique_ptr<HealthReader> healthFromFile(const QString &path)
{
    return std::make_unique<HealthFile>(path);
}
