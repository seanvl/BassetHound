// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "dataset.h"

#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <map>

namespace {
// These words are part of the saved file. Add to them, but never change them.
const QStringList KindWords{QStringLiteral("mood"), QStringLiteral("number"), QStringLiteral("yes-no"),
                            QStringLiteral("category"), QStringLiteral("note"),
                            QStringLiteral("leave-out")};
const QStringList CombineWords{QStringLiteral("average"), QStringLiteral("total"),
                               QStringLiteral("first"), QStringLiteral("last"),
                               QStringLiteral("highest"), QStringLiteral("lowest")};

double combined(const QList<double> &values, Combine how)
{
    switch (how) {
    case Combine::First:
        return values.first();
    case Combine::Last:
        return values.last();
    case Combine::Highest:
        return *std::max_element(values.cbegin(), values.cend());
    case Combine::Lowest:
        return *std::min_element(values.cbegin(), values.cend());
    case Combine::Average:
    case Combine::Total:
        break;
    }
    double sum = 0;
    for (const double value : values)
        sum += value;
    return how == Combine::Total ? sum : sum / values.size();
}
}

std::optional<double> Reading::number(const QString &text) const
{
    static const QRegularExpression grouped(QStringLiteral(R"(^[+-]?\d{1,3}(,\d{3})+(\.\d+)?$)"));
    static const QRegularExpression groupedComma(QStringLiteral(R"(^[+-]?\d{1,3}(\.\d{3})+(,\d+)?$)"));
    static const QRegularExpression plain(QStringLiteral(R"(^[+-]?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?$)"),
                                          QRegularExpression::CaseInsensitiveOption);
    QString digits = text.trimmed();
    digits.replace(QChar(0x2212), u'-'); // a typographic minus sign
    if (decimalComma && digits.contains(u',')) {
        if (groupedComma.match(digits).hasMatch())
            digits.remove(u'.');
        digits.replace(u',', u'.');
    } else if (!decimalComma && grouped.match(digits).hasMatch()) {
        digits.remove(u',');
    }
    if (!plain.match(digits).hasMatch())
        return std::nullopt;
    const double value = digits.toDouble();
    return std::isfinite(value) ? std::optional(value) : std::nullopt;
}

std::optional<double> Reading::mood(const QString &text) const
{
    if (const auto level = moodLevelFromName(text))
        return *level / 3.0;
    const auto value = number(text);
    if (!value || *value < low || *value > high || low >= high)
        return std::nullopt;
    return 2 * (*value - low) / (high - low) - 1;
}

std::optional<bool> Reading::yesNo(const QString &text)
{
    static const QStringList yes{QStringLiteral("yes"), QStringLiteral("y"), QStringLiteral("true"),
                                 QStringLiteral("1")};
    static const QStringList no{QStringLiteral("no"), QStringLiteral("n"), QStringLiteral("false"),
                                QStringLiteral("0")};
    const QString word = text.trimmed().toLower();
    if (yes.contains(word))
        return true;
    if (no.contains(word))
        return false;
    return std::nullopt;
}

std::optional<double> Reading::value(const QString &text) const
{
    switch (kind) {
    case Kind::Mood:
        return mood(text);
    case Kind::Number:
        return number(text);
    case Kind::YesNo:
        if (const auto answer = yesNo(text))
            return *answer ? 1.0 : 0.0;
        break;
    case Kind::Category:
    case Kind::Note:
    case Kind::LeaveOut:
        break;
    }
    return std::nullopt;
}

DailySeries DataSet::daily() const
{
    std::map<QDate, QList<double>> days;
    for (const Record &record : records) {
        if (const auto value = reading.value(record.text))
            days[record.when.day].append(*value);
    }
    if (days.empty())
        return {};
    DailySeries series{days.begin()->first, {}};
    series.values.resize(series.firstDay.daysTo(days.rbegin()->first) + 1);
    for (const auto &[day, values] : days)
        series.values[series.firstDay.daysTo(day)] = combined(values, reading.combine);
    return series;
}

QJsonObject DataSet::toJson() const
{
    QJsonArray rows;
    for (const Record &record : records)
        rows.append(QJsonArray{record.when.toString(), record.text});
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), reading.name},
            {QStringLiteral("unit"), reading.unit},
            {QStringLiteral("kind"), KindWords[int(reading.kind)]},
            {QStringLiteral("combine"), CombineWords[int(reading.combine)]},
            {QStringLiteral("low"), reading.low},
            {QStringLiteral("high"), reading.high},
            {QStringLiteral("decimalComma"), reading.decimalComma},
            {QStringLiteral("source"), source},
            {QStringLiteral("records"), rows}};
}

std::optional<DataSet> DataSet::fromJson(const QJsonObject &json)
{
    const auto kind = KindWords.indexOf(json[QStringLiteral("kind")].toString());
    const auto combine = CombineWords.indexOf(json[QStringLiteral("combine")].toString());
    DataSet set;
    set.id = json[QStringLiteral("id")].toString();
    if (kind < 0 || combine < 0 || set.id.isEmpty())
        return std::nullopt;
    set.reading.name = json[QStringLiteral("name")].toString();
    set.reading.unit = json[QStringLiteral("unit")].toString();
    set.reading.kind = Kind(kind);
    set.reading.combine = Combine(combine);
    set.reading.low = json[QStringLiteral("low")].toDouble(-1);
    set.reading.high = json[QStringLiteral("high")].toDouble(1);
    set.reading.decimalComma = json[QStringLiteral("decimalComma")].toBool();
    set.source = json[QStringLiteral("source")].toString();
    const QJsonArray rows = json[QStringLiteral("records")].toArray();
    set.records.reserve(rows.size());
    for (const QJsonValue row : rows) {
        const QJsonArray pair = row.toArray();
        const Record record{When::fromString(pair.at(0).toString()), pair.at(1).toString()};
        if (!record.when.day.isValid())
            return std::nullopt;
        set.records.append(record);
    }
    return set;
}

std::optional<int> moodLevelFromName(const QString &name)
{
    static const QStringList levels{
        QStringLiteral("very unpleasant"), QStringLiteral("unpleasant"),
        QStringLiteral("slightly unpleasant"), QStringLiteral("neutral"),
        QStringLiteral("slightly pleasant"), QStringLiteral("pleasant"),
        QStringLiteral("very pleasant")};
    const auto index = levels.indexOf(name.simplified().toLower());
    return index < 0 ? std::nullopt : std::optional(int(index) - 3);
}
