// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "chartsettings.h"

#include <QDir>

static const QString Compact = QStringLiteral("chart/compact");

ChartSettings::ChartSettings(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_file(QDir(folder).filePath(QStringLiteral("chart-settings.ini")), QSettings::IniFormat)
    , m_compact(m_file.value(Compact, false).toBool()) // the full scale if it can't be read
{
}

void ChartSettings::setCompact(bool compact)
{
    if (compact == m_compact)
        return;
    m_compact = compact;
    emit changed();
    m_file.setValue(Compact, compact);
    m_file.sync();
    if (m_file.status() == QSettings::AccessError)
        emit notSaved(tr("The chart changed, but the app could not remember that for the next time. Check that this device "
                         "has free space, then switch it again. Your data is fine."));
}
