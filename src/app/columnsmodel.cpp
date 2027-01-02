// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "columnsmodel.h"

#include "convert.h"
#include "text.h"

#include <QLocale>

using namespace basset;

static QString shown(double value)
{
    return QLocale().toString(value, 'g', 10);
}

static QString why(const ColumnFacts &facts, const Reading &reading)
{
    // The numbers behind a mood say little to a person, unless they picked them on a scale.
    const bool isExact = facts.numbers * 2 > facts.filled && !facts.wholeNumbers && reading.low == -1 && reading.high == 1;
    if (reading.isAboutMood() && isExact) {
        const auto level = [](double mood) { return toQt(moodLevelName(moodLevel(mood))); };
        const QString range = ColumnsModel::tr("Moods from %1 to %2.").arg(level(facts.lowest), level(facts.highest));
        return !reading.asYesNo ? range
            : range + u' ' + ColumnsModel::tr("Anything above Neutral counts as happy. The exact moods are kept.");
    }
    if (facts.filled == 0)
        return ColumnsModel::tr("Nothing in this column.");
    QStringList samples;
    for (const std::string &sample : facts.samples)
        samples.append(toQt(shortened(simplified(sample), 30)));
    const QString examples = samples.join(QStringLiteral(", "));
    if (facts.numbers == facts.filled) {
        if (facts.lowest == facts.highest)
            return ColumnsModel::tr("Always the number %1.").arg(shown(facts.lowest));
        return ColumnsModel::tr("Numbers from %1 to %2, such as %3.")
            .arg(shown(facts.lowest), shown(facts.highest), examples);
    }
    if (facts.yesNos == facts.filled)
        return ColumnsModel::tr("Yes or no answers, such as %1.").arg(examples);
    if (facts.fits(Kind::Number))
        return ColumnsModel::tr("Mostly numbers, such as %1.").arg(examples);
    if (facts.distinct <= 20 && facts.filled >= 2 * facts.distinct)
        return ColumnsModel::tr("Words that repeat, such as %1.").arg(examples);
    return ColumnsModel::tr("Text, such as %1.").arg(examples);
}

int ColumnsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_shown.size());
}

QHash<int, QByteArray> ColumnsModel::roleNames() const
{
    return {{NameRole, "name"}, {UnitRole, "unit"}, {KindRole, "kind"},
            {CombineRole, "combine"}, {CombinesRole, "combines"}, {SeveralRole, "several"},
            {LowRole, "low"}, {HighRole, "high"}, {WhyRole, "why"}, {KindsRole, "kinds"},
            {NameErrorRole, "nameError"}, {ScaleErrorRole, "scaleError"}, {KeyRole, "key"},
            {MatchRole, "match"}, {JoinRole, "join"}, {AboutRole, "about"}, {IsMoodRole, "aboutMood"},
            {DosesRole, "doses"}, {ByDoseRole, "byDose"}, {UnmarkedRole, "unmarked"}, {EmptyDaysRole, "emptyDays"}, {AsYesNoRole, "asYesNo"},
            {WasMedicationRole, "wasMedication"}, {IsSpanRole, "isSpan"}};
}

QVariant ColumnsModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Column &column = m_columns[m_shown[index.row()]];
    switch (role) {
    case NameRole:
        return toQt(column.reading.name);
    case UnitRole:
        return toQt(column.reading.unit);
    case KindRole:
        return int(column.reading.kind);
    case CombineRole:
        return int(combineOf(column.reading));
    case CombinesRole: {
        QVariantList choices;
        for (const Combine choice : combineChoices(column.reading))
            choices.append(int(choice));
        return choices;
    }
    case SeveralRole:
        return column.several;
    case LowRole:
        return QString::number(column.reading.low);
    case HighRole:
        return QString::number(column.reading.high);
    case WhyRole:
        return why(column.facts, column.reading);
    case KindsRole: {
        // Only what the values could be, so that a choice can't break the import.
        QVariantList kinds;
        for (int kind = 0; kind < int(Kind::LeaveOut); ++kind) {
            if (column.facts.fits(Kind(kind)) || kind == int(column.reading.kind))
                kinds.append(kind);
        }
        if (column.facts.fits(Kind::Medication) || column.reading.kind == Kind::Medication)
            kinds.append(int(Kind::Medication));
        return kinds;
    }
    case NameErrorRole:
        return column.nameError;
    case ScaleErrorRole:
        return column.scaleError;
    case KeyRole:
        return column.key;
    case MatchRole:
        return column.match;
    case JoinRole:
        return int(column.join);
    case AboutRole:
        return column.about;
    case IsMoodRole:
        return column.reading.isAboutMood();
    case DosesRole:
        return column.reading.kind == Kind::Medication ? column.doses : QVariantMap();
    case ByDoseRole:
        return column.reading.medication.byDose.value_or(false);
    case AsYesNoRole:
        return column.reading.asYesNo;
    case WasMedicationRole:
        return column.wasMedication;
    case IsSpanRole:
        return column.reading.entry == Entry::Span;
    case EmptyDaysRole:
        return column.reading.canBeNone() ? column.emptyDays : 0;
    case UnmarkedRole:
        return int(column.reading.medication.unmarked);
    }
    return {};
}

ColumnsModel::Column *ColumnsModel::at(int row)
{
    return row >= 0 && row < m_shown.size() ? &m_columns[m_shown[row]] : nullptr;
}

int ColumnsModel::rowOf(const QString &key) const
{
    for (int row = 0; row < m_shown.size(); ++row) {
        if (m_columns[m_shown[row]].key == key)
            return row;
    }
    return -1;
}

void ColumnsModel::changed(int row)
{
    m_isTouched = true;
    emit dataChanged(index(row), index(row));
    emit edited();
}

void ColumnsModel::setName(int row, const QString &name)
{
    if (Column *column = at(row)) {
        column->reading.name = name.toStdString();
        column->nameError.clear();
        changed(row);
    }
}

void ColumnsModel::setUnit(int row, const QString &unit)
{
    if (Column *column = at(row)) {
        column->reading.unit = unit.toStdString();
        changed(row);
    }
}

void ColumnsModel::setKind(int row, int kind)
{
    Column *column = at(row);
    if (column && kind >= 0 && (kind < int(Kind::LeaveOut) || kind == int(Kind::Medication))) {
        column->reading.kind = Kind(kind);
        column->scaleError.clear();
        column->nameError.clear();
        changed(row);
    }
}

void ColumnsModel::setAsYesNo(int row, bool asYesNo)
{
    if (Column *column = at(row)) {
        column->reading.asYesNo = asYesNo;
        changed(row);
    }
}

void ColumnsModel::setLeftOut(int row, bool leftOut)
{
    Column *column = at(row);
    if (!column || leftOut == (column->reading.kind == Kind::LeaveOut))
        return;
    if (leftOut) {
        column->reading.keptKind = column->reading.kind;
        column->reading.kind = Kind::LeaveOut;
    } else {
        // Left out in an earlier session, or empty: make a fresh guess.
        Reading fresh = column->reading;
        guess(fresh, column->facts);
        if (fresh.kind == Kind::LeaveOut)
            fresh.kind = Kind::Note;
        column->reading.kind = column->reading.keptKind.value_or(fresh.kind);
        column->reading.keptKind.reset();
    }
    column->nameError.clear();
    changed(row);
}

void ColumnsModel::setByDose(int row, bool byDose)
{
    if (Column *column = at(row)) {
        column->reading.medication.byDose = byDose;
        changed(row);
    }
}

void ColumnsModel::setUnmarked(int row, int unmarked)
{
    Column *column = at(row);
    if (column && unmarked >= int(Unmarked::Unknown) && unmarked <= int(Unmarked::Skipped)) {
        column->reading.medication.unmarked = Unmarked(unmarked);
        changed(row);
    }
}

void ColumnsModel::setCombine(int row, int combine)
{
    Column *column = at(row);
    if (column && combine >= 0 && combine <= int(Combine::Lowest)) {
        column->reading.combine = Combine(combine);
        changed(row);
    }
}

void ColumnsModel::setJoin(int row, int join)
{
    Column *column = at(row);
    if (column && !column->match.isEmpty() && join >= int(Join::Ask) && join <= int(Join::UseNew)) {
        column->join = Join(join);
        changed(row);
    }
}

void ColumnsModel::setScale(int row, const QString &low, const QString &high)
{
    Column *column = at(row);
    if (!column)
        return;
    // Someone may type 0,5 or 0.5, whatever the file uses.
    const auto read = [](QString text) {
        return Reading().number(text.replace(u',', u'.').toStdString());
    };
    const auto from = read(low);
    const auto to = read(high);
    column->scaleError.clear();
    if (!from || !to)
        column->scaleError = tr("Type a number in both places, such as 1 and 10.");
    else if (*from >= *to)
        column->scaleError = tr("The Very Unpleasant number has to be lower than the Very Pleasant one.");
    else if (column->facts.numbers && (*from > column->facts.lowest || *to < column->facts.highest))
        column->scaleError = tr("This column goes from %1 to %2. Choose a scale that includes both.")
            .arg(shown(column->facts.lowest), shown(column->facts.highest));
    if (column->scaleError.isEmpty()) {
        column->reading.low = *from;
        column->reading.high = *to;
    }
    changed(row);
}

void ColumnsModel::setColumns(const QList<Column> &columns)
{
    beginResetModel();
    m_columns = columns;
    m_isTouched = false;
    m_shown.clear();
    for (int i = 0; i < m_columns.size(); ++i) {
        if (m_columns[i].shown)
            m_shown.append(i);
    }
    endResetModel();
    emit edited();
}

void ColumnsModel::remove(const QString &key)
{
    for (int row = 0; row < m_shown.size(); ++row) {
        const int position = m_shown[row];
        if (m_columns[position].key != key)
            continue;
        beginRemoveRows({}, row, row);
        m_columns.removeAt(position);
        m_shown.removeAt(row);
        for (int &later : m_shown) {
            if (later > position)
                --later;
        }
        endRemoveRows();
        emit edited();
        return;
    }
}

void ColumnsModel::replace(const Column &column)
{
    for (int row = 0; row < m_shown.size(); ++row) {
        if (at(row)->key == column.key) {
            *at(row) = column;
            emit dataChanged(index(row), index(row));
            emit edited();
        }
    }
}

bool ColumnsModel::validate(const QStringList &taken)
{
    bool good = true;
    QStringList used = taken;
    for (int row = 0; row < m_shown.size(); ++row) {
        Column &column = m_columns[m_shown[row]];
        Reading &reading = column.reading;
        column.nameError.clear();
        if (reading.kind != Kind::LeaveOut && !column.isJoined()) {
            reading.name = simplified(reading.name);
            const QString name = toQt(reading.name);
            if (name.isEmpty())
                column.nameError = tr("Type a name, such as Mood or Steps.");
            else if (used.contains(name, Qt::CaseInsensitive))
                column.nameError = tr("This project already has something called %1. Type a different name.")
                    .arg(name);
            used.append(name);
            good = good && column.nameError.isEmpty()
                && (reading.kind != Kind::Mood || column.scaleError.isEmpty());
        }
    }
    if (!m_shown.isEmpty())
        emit dataChanged(index(0), index(int(m_shown.size()) - 1));
    return good;
}
