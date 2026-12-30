// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QByteArray>
#include <QList>
#include <QStringList>

// A CSV file split into rows and cells, before anyone decides what they mean.
struct CsvRow
{
    int line = 0; // where the row starts in the file, counting from 1
    QString text; // the row as it was written
    QStringList cells;
};

struct CsvTable
{
    QStringList names; // the column names, from the first line
    QList<CsvRow> rows;
    QChar separator = QLatin1Char(',');
    int unclosedQuoteLine = 0; // the line of a quote that never ends, or 0
};

// Finds out whether the file uses commas, semicolons, tabs or upright bars.
// Lines without any text are left out. Cells are trimmed.
CsvTable readCsv(const QString &text);

// UTF-8, UTF-16 or, for older files, Latin-1.
QString decodeText(const QByteArray &bytes);
