// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "csv.h"

#include <QStringDecoder>

#include <algorithm>

namespace {
constexpr QChar Quote = u'"';

// The separator that appears most often in the first line, outside quotes.
QChar findSeparator(const QString &text)
{
    const QString candidates = QStringLiteral(",;\t|");
    QList<int> counts(candidates.size(), 0);
    bool quoted = false;
    bool started = false;
    for (const QChar c : text) {
        if (c == Quote)
            quoted = !quoted;
        else if (!quoted && (c == u'\n' || c == u'\r') && started)
            break;
        else if (const auto i = candidates.indexOf(c); i >= 0 && !quoted)
            ++counts[i];
        started = started || !c.isSpace();
    }
    const auto best = std::max_element(counts.cbegin(), counts.cend());
    return *best == 0 ? QChar(u',') : candidates[best - counts.cbegin()];
}
}

CsvTable readCsv(const QString &text)
{
    CsvTable table;
    table.separator = findSeparator(text);

    CsvRow row;
    row.line = 1;
    QString cell;
    qsizetype rowStart = 0;
    int line = 1;
    int quoteLine = 0; // where the open quote started, or 0 outside quotes
    bool hasNames = false;

    const auto endCell = [&] {
        row.cells.append(cell.trimmed());
        cell.clear();
    };
    const auto endRow = [&](qsizetype end) {
        endCell();
        const bool blank = std::all_of(row.cells.cbegin(), row.cells.cend(),
                                       [](const QString &c) { return c.isEmpty(); });
        if (!blank && !hasNames) {
            table.names = row.cells;
            hasNames = true;
        } else if (!blank) {
            row.text = text.mid(rowStart, end - rowStart);
            table.rows.append(row);
        }
        row = {};
    };

    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (quoteLine) {
            if (c == Quote && i + 1 < text.size() && text[i + 1] == Quote) {
                cell += Quote;
                ++i;
            } else if (c == Quote) {
                quoteLine = 0;
            } else {
                line += c == u'\n';
                cell += c;
            }
        } else if (c == Quote && cell.trimmed().isEmpty()) {
            cell.clear();
            quoteLine = line;
        } else if (c == table.separator) {
            endCell();
        } else if (c == u'\n' || c == u'\r') {
            endRow(i);
            if (c == u'\r' && i + 1 < text.size() && text[i + 1] == u'\n')
                ++i;
            row.line = ++line;
            rowStart = i + 1;
        } else {
            cell += c;
        }
    }
    table.unclosedQuoteLine = quoteLine;
    endRow(text.size());
    return table;
}

QString decodeText(const QByteArray &bytes)
{
    if (const auto encoding = QStringConverter::encodingForData(bytes))
        return QStringDecoder(*encoding).decode(bytes);
    QStringDecoder utf8(QStringConverter::Utf8);
    const QString text = utf8.decode(bytes);
    // Converting it back also catches a file that stops in the middle of a letter.
    return utf8.hasError() || text.toUtf8() != bytes ? QString::fromLatin1(bytes) : text;
}
