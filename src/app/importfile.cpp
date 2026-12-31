// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "importfile.h"

#include <QDateTime>
#include <QTimeZone>
#include <QUuid>

using namespace basset;

std::string newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
}

ImportDraft readDraft(const QByteArray &bytes, FileError &error)
{
    // Looking up the zone is slow on some systems, so it happens once.
    const QTimeZone zone = QTimeZone::systemTimeZone();
    return ImportDraft::read({bytes.constData(), size_t(bytes.size())}, error, [zone](std::int64_t utc) {
        return zone.offsetFromUtc(QDateTime::fromSecsSinceEpoch(utc)) / 60;
    });
}

std::vector<DataSet> newDataSets(const ImportDraft &draft, const QString &fileName)
{
    std::vector<DataSet> sets = draft.dataSets();
    for (DataSet &set : sets) {
        set.id = newId();
        set.source = fileName.toStdString();
    }
    return sets;
}
