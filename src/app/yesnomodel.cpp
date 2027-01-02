// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "yesnomodel.h"

#include "medication.h"
#include "spans.h"

#include "convert.h"
#include "layertext.h"
#include "text.h"
#include "yesnotext.h"

#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <cmath>

using namespace basset;

namespace {
YesNoText textOf(const YesNoModel::Row &row)
{
    return {row.layer, row.reading ? &*row.reading : nullptr, row.rule};
}

DailyValues asNumbers(const YesDays &days)
{
    DailyValues values;
    for (const auto &[day, yes] : days)
        values.emplace_hint(values.end(), day, yes ? 1 : 0);
    return values;
}

// Only all of the days are 100%, and only none of them are 0%.
QString percent(double share)
{
    const int rounded = share <= 0 ? 0 : share >= 1 ? 100 : std::clamp(int(std::lround(share * 100)), 1, 99);
    return QStringLiteral("%1%").arg(rounded);
}

QString date(Day day, const QString &format)
{
    return QLocale().toString(toQt(day), format);
}
}

YesNoModel::YesNoModel(std::function<const Project *()> project, std::function<bool(const Project &)> save,
                       QObject *parent)
    : QObject(parent)
    , m_project(std::move(project))
    , m_save(std::move(save))
{
}

YesNoModel::Row YesNoModel::rowFor(const Project &project, const ChartItem &item) const
{
    Row row;
    row.item = item;
    const DayRange all = project.recordedDays().value_or(DayRange{});
    row.layer = ChartLayer::onItsScale(project, item, all.first, all.last).value_or(ChartLayer());
    const bool isEdited = m_tried && toQt(itemKey(item)) == m_editing;
    if (const auto *id = std::get_if<std::string>(&item)) {
        const DataSet &set = *project.find(*id);
        row.reading = set.reading;
        if (isEdited) {
            Reading reading = set.reading;
            reading.yes.from = m_tried;
            row.rule = settled(reading, set.shown());
            row.days = yesDays(set.shown(), reading);
        } else {
            row.rule = settled(set.reading, set.shown());
            row.days = yesDays(set.shown(), set.reading);
        }
        if (holdsSpans(set)) {
            for (const auto &[day, value] : row.layer.values)
                row.days[day] = value >= 0.5;
        }
        // A medication is a yes on days when it was taken, and there is no line to move.
        if (set.reading.kind == Kind::Medication) {
            for (const auto &[day, taken] : takenDays(row.layer.course, all.first, all.last))
                row.days[day] = taken > 0;
            row.layer.form = ChartLayer::Form::YesNo;
            row.reading->kind = Kind::YesNo;
            // The names of the app may be saved as if the user had typed them.
            const std::string taken = row.takenName(true).toStdString();
            const std::string notTaken = row.takenName(false).toStdString();
            if (row.rule.yes.empty() || row.rule.yes == taken) {
                row.rule.yes = taken;
                if (row.rule.no.empty())
                    row.rule.no = notTaken;
                row.isTaken = row.rule.no == notTaken;
                row.reading->yes = row.rule;
            }
        }
        return row;
    }
    // Weather is saved in NASA's units, and shown in those of the user's country.
    const Layer layer = std::get<Layer>(item);
    const LayerText::Shown shown = LayerText::shownAs(layer);
    if (const auto saved = project.yesRules.find(layer); saved != project.yesRules.end())
        row.rule = saved->second;
    if (isEdited)
        row.rule.from = m_tried;
    else if (row.rule.from)
        row.rule.from = *row.rule.from * shown.factor + shown.offset;
    else if (layer == Layer::Rain || layer == Layer::Snow)
        row.rule.from = shown.factor; // 1 mm or 1 cm, as in the other answers
    else
        row.rule.from = suggestedFrom(row.layer.values);
    row.days = yesDays(row.layer.values, row.rule);
    return row;
}

QString YesNoModel::Row::takenName(bool taken) const
{
    return layer.course.days.empty() ? QString() : (taken ? tr("%1 taken") : tr("%1 not taken")).arg(layer.name);
}

void YesNoModel::read()
{
    m_rows.clear();
    m_notShown.clear();
    const Project *project = m_project();
    const DataSet *main = project ? project->mainMeasure() : nullptr;
    if (!main)
        return;
    m_rows.push_back(rowFor(*project, main->id));
    QStringList notShown;
    for (const ChartItem &item : project->shownLayers()) {
        if (int(m_rows.size()) <= m_limit)
            m_rows.push_back(rowFor(*project, item));
        else
            notShown.append(ChartLayer::nameOf(*project, item));
    }
    m_notShown = notShown.join(QStringLiteral(", "));
}

void YesNoModel::compare()
{
    m_mixes = {};
    m_against.clear();
    m_mix = -1;
    m_day.reset();
    if (m_rows.empty() || m_rows[0].days.empty())
        return;
    m_to = m_rows[0].days.rbegin()->first;
    m_from = m_rows[0].days.begin()->first;
    if (m_days > 0)
        m_from = std::max(m_from, Day(m_to.number() - m_days + 1));
    std::vector<YesDays> others;
    for (size_t i = 1; i < m_rows.size(); ++i)
        others.push_back(m_rows[i].days);
    m_mixes = mixesOf(m_rows[0].days, others, m_from, m_to);
    if (others.empty())
        return; // with one row there are no groups to be unlike
    for (const Mix &mix : m_mixes.mixes)
        m_against.insert(mix.against().begin(), mix.against().end());
}

void YesNoModel::refresh()
{
    m_tried.reset();
    read();
    if (!edited())
        m_editing.clear();
    compare();
    emit changed();
    emit picked();
}

void YesNoModel::setDays(int days)
{
    if (days == m_days)
        return;
    m_days = days;
    compare();
    emit changed();
    emit picked();
}

void YesNoModel::setGrouped(bool grouped)
{
    if (grouped == m_grouped)
        return;
    m_grouped = grouped;
    m_mix = -1;
    emit changed();
    emit picked();
}

void YesNoModel::setLimit(int limit)
{
    if (limit == m_limit)
        return;
    m_limit = limit;
    refresh();
}

QVariantList YesNoModel::rowList() const
{
    QVariantList list;
    for (const Row &row : m_rows) {
        list.append(QVariantMap{{QStringLiteral("key"), toQt(itemKey(row.item))},
                                {QStringLiteral("name"), row.layer.name},
                                {QStringLiteral("yes"), textOf(row).name(true)},
                                {QStringLiteral("no"), textOf(row).name(false)},
                                {QStringLiteral("rule"), textOf(row).rule()},
                                {QStringLiteral("shortRule"), textOf(row).shortRule()}});
    }
    return list;
}

// Each row is compared on all of its own days, so that a row with many gaps does not
// change what the others say.
std::vector<YesNoModel::Found> YesNoModel::findEach() const
{
    std::vector<Found> found;
    if (m_rows.empty() || m_rows[0].days.empty())
        return found;
    const DailyValues first = asNumbers(m_rows[0].days);
    for (size_t i = 1; i < m_rows.size(); ++i) {
        const Matched matched = match(first, asNumbers(m_rows[i].days), m_from, m_to);
        found.push_back({&m_rows[i], halves(matched.pairs, 0.5), basset::answer(matched.pairs)});
    }
    return found;
}

// The days when a medication was taken, by its dose, if the user wants the doses apart.
std::vector<std::pair<QString, Group>> YesNoModel::findDoses(const Row &row) const
{
    std::vector<std::pair<QString, Group>> found;
    const Course &course = row.layer.course;
    if (row.layer.isTogether() || course.spans.empty())
        return found;
    DailyValues places;
    for (const auto &[day, taken] : row.days) {
        // A dose can count for longer than it was taken, so it is the last one that had started.
        const auto next = std::upper_bound(course.spans.begin(), course.spans.end(), day,
                                           [](Day one, const DoseSpan &span) { return one < span.first; });
        if (!taken || next == course.spans.begin())
            continue;
        const auto dose = std::find(course.doses.begin(), course.doses.end(), std::prev(next)->amounts);
        if (dose != course.doses.end())
            places[day] = double(dose - course.doses.begin());
    }
    const auto groups = byCategory(match(asNumbers(m_rows[0].days), places, m_from, m_to).pairs, course.doses.size());
    for (size_t i = 0; i < groups.size(); ++i) {
        if (groups[i].days)
            found.emplace_back(course.doses[i].empty() ? tr("Amount not known") : toQt(inWords(course.doses[i])), groups[i]);
    }
    return found;
}

QString YesNoModel::comparisonsTitle() const
{
    return m_rows.size() < 2 ? QString() : tr("%1, one thing at a time").arg(textOf(m_rows[0]).name(true));
}

QVariantList YesNoModel::comparisons() const
{
    QVariantList list;
    for (const Found &one : findEach()) {
        const auto sideOf = [](const QString &name, const Group &group, bool isPart) {
            return QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("share"), group.average},
                               {QStringLiteral("percent"), group.days ? percent(group.average) : QString()},
                               {QStringLiteral("hasDays"), group.days > 0}, {QStringLiteral("isPart"), isPart},
                               {QStringLiteral("days"), group.days == 0 ? tr("No days") : daysText(int(group.days))}};
        };
        const auto side = [&](bool yes) {
            // The name of the row is above both, so they don't repeat it where the app named them.
            const bool isPlain = one.row->layer.form == ChartLayer::Form::YesNo && one.row->rule.yes.empty() && one.row->rule.no.empty();
            const QString name = one.row->isTaken ? (yes ? tr("Taken") : tr("Not taken"))
                : isPlain ? (yes ? tr("Yes") : tr("No")) : textOf(*one.row).name(yes);
            return sideOf(name, one.groups[yes ? 1 : 0], false);
        };
        QVariantList sides{side(true)};
        for (const auto &[name, group] : findDoses(*one.row))
            sides.append(sideOf(name, group, true));
        sides.append(side(false));
        const Verdict verdict = one.answer.verdict;
        list.append(QVariantMap{{QStringLiteral("name"), one.row->layer.name},
                                {QStringLiteral("note"), verdict == Verdict::StrongLink ? tr("Strong link")
                                     : verdict == Verdict::Link ? tr("Link")
                                     : verdict == Verdict::MayBeChance ? tr("Could be chance")
                                     : verdict == Verdict::NoClearLink ? tr("No clear link") : tr("Not enough data")},
                                {QStringLiteral("sides"), sides}});
    }
    return list;
}

QVariantMap YesNoModel::answer() const
{
    const std::vector<Found> found = findEach();
    if (found.empty())
        return {};
    const YesNoText main = textOf(m_rows[0]);
    int moreNeeded = found[0].answer.moreNeeded;
    for (const Found &one : found)
        moreNeeded = std::min(moreNeeded, one.answer.moreNeeded);
    const auto isLink = [](const Found &one) {
        return one.answer.verdict == Verdict::Link || one.answer.verdict == Verdict::StrongLink;
    };
    const auto strength = [&](const Found &one) { return isLink(one) ? std::abs(*one.answer.correlation) : 0; };
    const Found &best = *std::max_element(found.begin(), found.end(), [&](const Found &a, const Found &b) {
        return strength(a) < strength(b);
    });
    QStringList unlinked;
    for (const Found &one : found) {
        if (one.answer.verdict == Verdict::NoClearLink)
            unlinked.append(textOf(*one.row).midSentence(one.row->layer.name));
    }

    const auto say = [](const QString &verdict, const QString &sentence, const QString &more, const QString &rest = {}) {
        return QVariantMap{{QStringLiteral("verdict"), verdict}, {QStringLiteral("sentence"), sentence},
                           {QStringLiteral("more"), more}, {QStringLiteral("rest"), rest}};
    };
    if (isLink(best)) {
        const YesNoText other = textOf(*best.row);
        const bool withYes = *best.answer.correlation > 0;
        const Group &with = best.groups[withYes ? 1 : 0];
        const Group &without = best.groups[withYes ? 0 : 1];
        return say(best.answer.verdict == Verdict::StrongLink ? tr("There is a strong link") : tr("There is a link"),
                   tr("%1 went with %2.").arg(main.exact(true), other.midSentence(other.exact(withYes))),
                   tr("That was so on %1 of those %2 days, and on %3 of the other %4. It does not prove that one "
                      "caused the other.")
                       .arg(percent(with.average)).arg(with.days).arg(percent(without.average)).arg(without.days),
                   unlinked.isEmpty() ? QString() : tr("No clear link: %1.").arg(unlinked.join(QStringLiteral(", "))));
    }
    for (const Found &one : found) {
        if (one.answer.verdict != Verdict::MayBeChance)
            continue;
        const YesNoText other = textOf(*one.row);
        return say(tr("Could be chance"),
                   tr("%1 went with %2, but that could be chance.")
                       .arg(main.exact(true), other.midSentence(other.exact(*one.answer.correlation > 0))),
                   tr("At least one of them changed slowly here, and two things that have nothing to do with each other "
                      "often seem to move together then. A longer time range can make it clearer."),
                   unlinked.isEmpty() ? QString() : tr("No clear link: %1.").arg(unlinked.join(QStringLiteral(", "))));
    }
    if (!unlinked.isEmpty())
        return say(tr("No clear link"), tr("No clear link between %1 and %2.")
                       .arg(main.midSentence(main.exact(true)), unlinked.size() < 2 ? unlinked.join(QString())
                                : tr("%1 or %2").arg(unlinked.mid(0, unlinked.size() - 1).join(QStringLiteral(", ")), unlinked.last())),
                   tr("That is worth knowing too."));
    if (moreNeeded > 0)
        return say(tr("Not enough data"), tr("Not enough days to say yet."),
                   tr("About %1 more are needed. Try a longer time range, or keep logging.").arg(moreNeeded));
    return say(tr("Not enough data"), tr("Nothing changed, so there is nothing to compare."),
               tr("One of the rows is the same on every one of these days. Tap its name to change what counts as yes."));
}

QString YesNoModel::mixesTitle() const
{
    return m_rows.empty() ? QString() : tr("%1 in each group").arg(textOf(m_rows[0]).name(true));
}

QString YesNoModel::mixName(const Mix &mix) const
{
    QStringList parts;
    for (size_t i = 0; i < mix.answers.size(); ++i) {
        const QString part = sideName(i + 1, mix.answers[i]);
        parts.append(i ? textOf(m_rows[i + 1]).midSentence(part) : part);
    }
    return parts.isEmpty() ? tr("All days") : parts.join(QStringLiteral(", "));
}

QString YesNoModel::sideName(size_t row, bool yes) const
{
    return textOf(m_rows[row]).name(yes);
}

QString YesNoModel::shareOf(const Mix &mix, bool withName) const
{
    const QString share = percent(mix.share());
    return withName ? tr("%1 %2").arg(share, textOf(m_rows[0]).brief(true)) : share;
}

QString YesNoModel::shareOfDays(const Mix &mix) const
{
    return textOf(m_rows[0]).shareOfDays(percent(mix.share()), mix.days());
}

QString YesNoModel::daysText(int days)
{
    return days == 1 ? tr("only 1 day") : isFew(days) ? tr("only %1 days").arg(days) : tr("%1 days").arg(days);
}

QVariantList YesNoModel::mixList() const
{
    QVariantList list;
    for (const Mix &mix : m_mixes.mixes) {
        QVariantList sides;
        for (size_t i = 0; i < mix.answers.size(); ++i)
            sides.append(QVariantMap{{QStringLiteral("name"), sideName(i + 1, mix.answers[i])}, {QStringLiteral("yes"), bool(mix.answers[i])}});
        list.append(QVariantMap{{QStringLiteral("name"), mixName(mix)}, {QStringLiteral("sides"), sides}, {QStringLiteral("percent"), shareOf(mix, true)},
                                {QStringLiteral("share"), mix.share()},
                                {QStringLiteral("text"), shareOfDays(mix) + (isFew(mix.days()) ? tr(", few days") : QString())},
                                {QStringLiteral("days"), isFew(mix.days()) ? daysText(mix.days()) : tr("of %1 days").arg(mix.days())}});
    }
    return list;
}

QString YesNoModel::valuesOn(Day day) const
{
    QStringList parts;
    for (const Row &row : m_rows) {
        const auto value = row.layer.values.find(day);
        const auto answer = row.days.find(day);
        // A day logged as yes or no has no value on a scale that came later.
        const QString text = value != row.layer.values.end() ? row.layer.figure(value->second)
            : answer != row.days.end() && !row.layer.course.days.empty() ? (answer->second ? tr("between doses") : tr("not taken"))
            : answer != row.days.end() ? (answer->second ? tr("yes") : tr("no")) : tr("nothing recorded");
        parts.append(tr("%1: %2").arg(row.layer.name, text));
    }
    return parts.join(QStringLiteral(" \u00b7 "));
}

QVariantList YesNoModel::againstList() const
{
    QVariantList list;
    for (auto day = m_against.rbegin(); day != m_against.rend(); ++day) {
        list.append(QVariantMap{{QStringLiteral("day"), day->number()},
                                {QStringLiteral("date"), date(*day, QStringLiteral("ddd, MMM d, yyyy"))},
                                {QStringLiteral("values"), valuesOn(*day)}});
    }
    return list;
}

QString YesNoModel::note() const
{
    if (m_mixes.mixes.empty())
        return {};
    const QString pattern = tr("A pattern needs %1 or more alike days, with at least %2 in 10 the same.")
                                .arg(PatternDays).arg(int(std::lround(PatternShare * 10)));
    if (!m_grouped)
        return tr("A gap is a day with nothing recorded.") + u' ' + pattern;
    return tr("Each group holds days that are alike in every row but the first. On top is the share of them %1.")
               .arg((textOf(m_rows[0]).namesDays() ? tr("that are %1") : tr("with %1"))
                        .arg(textOf(m_rows[0]).midSentence(sideName(0, true))))
        + u' ' + pattern;
}

QString YesNoModel::missing() const
{
    if (m_rows.empty() || m_rows[0].days.empty())
        return {};
    QStringList parts;
    if (m_mixes.mixes.empty()) {
        parts.append(tr("No day has a record for every row, so there is nothing to group. Switch off the row with "
                        "the most gaps, or choose a longer time range."));
    } else if (m_mixes.leftOut) {
        parts.append((m_mixes.leftOut == 1 ? tr("%1 day has something missing, and is in no group.")
                                               : tr("%1 days have something missing, and are in no group."))
                             .arg(m_mixes.leftOut));
    }
    if (!m_notShown.isEmpty())
        parts.append(tr("Only %1 rows fit under the first one, so this is left out: %2.").arg(m_limit).arg(m_notShown));
    return parts.join(u' ');
}

void YesNoModel::pickDay(int number)
{
    const Day day(number);
    int mix = -1;
    if (m_grouped) {
        for (size_t i = 0; i < m_mixes.mixes.size(); ++i) {
            const Mix &one = m_mixes.mixes[i];
            for (const auto *days : {&one.yes, &one.no}) {
                if (std::binary_search(days->begin(), days->end(), day))
                    mix = int(i);
            }
        }
    }
    if (m_day && *m_day == day && mix == m_mix)
        return;
    m_day = day;
    m_mix = mix;
    emit picked();
}

void YesNoModel::pickMix(int mix)
{
    m_day.reset();
    m_mix = mix == m_mix || size_t(mix) >= m_mixes.mixes.size() ? -1 : mix;
    emit picked();
}

QString YesNoModel::pickedTitle() const
{
    if (m_day)
        return date(*m_day, QStringLiteral("dddd, MMM d, yyyy"));
    return m_mix >= 0 ? mixName(m_mixes.mixes[size_t(m_mix)]) : (m_grouped ? tr("Tap a group") : tr("Tap any day"));
}

QString YesNoModel::pickedText() const
{
    if (m_day)
        return valuesOn(*m_day) + (isAgainst(*m_day) ? QStringLiteral(". ") + tr("This day went against the others like it.")
                                                     : QString());
    return m_mix >= 0 ? tr("%1: %2 of these %3 days.").arg(shareOf(m_mixes.mixes[size_t(m_mix)], true))
                            .arg(m_mixes.mixes[size_t(m_mix)].yes.size()).arg(m_mixes.mixes[size_t(m_mix)].days())
                      : tr("What was recorded shows up here.");
}

static constexpr size_t MostDays = 100; // a list of thousands would be slow, and nobody reads it

QVariantList YesNoModel::pickedDays() const
{
    QVariantList list;
    if (m_mix < 0)
        return list;
    const Mix &mix = m_mixes.mixes[size_t(m_mix)];
    std::vector<Day> days = mix.yes;
    days.insert(days.end(), mix.no.begin(), mix.no.end());
    std::sort(days.rbegin(), days.rend());
    for (size_t i = 0; i < std::min(days.size(), MostDays); ++i) {
        list.append(QVariantMap{{QStringLiteral("day"), days[i].number()},
                                {QStringLiteral("date"), date(days[i], QStringLiteral("ddd, MMM d, yyyy"))},
                                {QStringLiteral("values"), valuesOn(days[i])},
                                {QStringLiteral("against"), isAgainst(days[i])}});
    }
    return list;
}

QString YesNoModel::pickedDaysNote() const
{
    const int days = m_mix < 0 ? 0 : int(m_mixes.mixes[size_t(m_mix)].days());
    return size_t(days) > MostDays ? tr("These are the newest %1 of %2 days.").arg(MostDays).arg(days) : QString();
}

const YesNoModel::Row *YesNoModel::edited() const
{
    const auto it = std::find_if(m_rows.begin(), m_rows.end(),
                                 [this](const Row &row) { return toQt(itemKey(row.item)) == m_editing; });
    return it == m_rows.end() ? nullptr : &*it;
}

void YesNoModel::setEditing(const QString &key)
{
    if (key == m_editing)
        return;
    m_editing = key;
    refresh();
}

QVariantMap YesNoModel::editor() const
{
    const Row *row = edited();
    if (!row)
        return {};
    const YesNoText text = textOf(*row);
    YesRule unnamed = row->rule;
    unnamed.yes.clear();
    unnamed.no.clear();
    const YesNoText suggested(row->layer, row->reading ? &*row->reading : nullptr, unnamed);
    const bool isMood = row->reading && row->reading->kind == Kind::Mood;
    const bool isMedication = !row->layer.course.days.empty();
    const bool isWords = row->layer.form == ChartLayer::Form::Words;
    const bool isYesNo = row->layer.form == ChartLayer::Form::YesNo;
    QVariantMap map{{QStringLiteral("name"), row->layer.name},
                    {QStringLiteral("yesName"), toQt(row->rule.yes) == row->takenName(true) ? QString() : toQt(row->rule.yes)},
                    {QStringLiteral("noName"), toQt(row->rule.no) == row->takenName(false) ? QString() : toQt(row->rule.no)},
                    {QStringLiteral("suggestedYes"), isMedication ? row->takenName(true) : suggested.name(true)},
                    {QStringLiteral("suggestedNo"), isMedication ? row->takenName(false) : suggested.name(false)},
                    {QStringLiteral("rule"), text.rule()},
                    {QStringLiteral("way"), isWords ? QStringLiteral("words") : isYesNo ? QStringLiteral("none")
                                                                                       : QStringLiteral("from")},
                    {QStringLiteral("below"), row->rule.below},
                    {QStringLiteral("canTurn"), !isMood}};
    const YesRule saved = savedRule();
    map[QStringLiteral("isChanged")] = saved.from || saved.below || !saved.words.empty();

    if (isWords) {
        QVariantList words;
        for (const QString &word : row->layer.words) {
            const auto &chosen = row->rule.words;
            words.append(QVariantMap{{QStringLiteral("word"), word},
                                     {QStringLiteral("chosen"), std::find(chosen.begin(), chosen.end(), word.toStdString()) != chosen.end()}});
        }
        map[QStringLiteral("words")] = words;
        map[QStringLiteral("why")] = tr("Suggested: the one with the most days.");
    } else if (!isYesNo && !row->layer.values.empty()) {
        double low = isMood ? -2 : row->layer.values.begin()->second;
        double high = isMood ? 3 : low;
        for (const auto &[day, value] : row->layer.values) {
            low = isMood ? low : std::min(low, value);
            high = isMood ? high : std::max(high, value);
        }
        const double step = isMood ? 1 : sensibleStep(high - low);
        low = std::floor(low / step + 1e-9) * step;
        high = std::ceil(high / step - 1e-9) * step;
        map[QStringLiteral("from")] = *row->rule.from;
        map[QStringLiteral("low")] = low;
        map[QStringLiteral("high")] = high;
        map[QStringLiteral("step")] = step;
        map[QStringLiteral("lowText")] = isMood ? toQt(moodLevelName(-3)) : YesNoText::figure(row->layer, low);
        map[QStringLiteral("highText")] = isMood ? toQt(moodLevelName(3)) : YesNoText::figure(row->layer, high);

        // How the days are spread, to see what the line cuts through.
        const double bottom = isMood ? -3 : low;
        const int bins = isMood ? 7 : std::clamp(int(std::lround((high - low) / step)) + 1, 1, 18);
        std::vector<int> yes(static_cast<size_t>(bins));
        std::vector<int> no(static_cast<size_t>(bins));
        for (auto it = row->layer.values.lower_bound(m_from); it != row->layer.values.end() && !(m_to < it->first); ++it) {
            const double value = isMood ? moodAnswerLevel(it->second) : it->second;
            const double share = isMood ? (value + 3) / 7 : high > bottom ? (value - bottom) / (high - bottom) : 0;
            const auto bin = size_t(std::clamp(int(share * bins + 1e-9), 0, bins - 1));
            ++(row->rule.allows(value) ? yes : no)[bin];
        }
        int most = 1;
        for (size_t i = 0; i < yes.size(); ++i)
            most = std::max(most, yes[i] + no[i]);
        QVariantList bars;
        for (size_t i = 0; i < yes.size(); ++i)
            bars.append(QVariantMap{{QStringLiteral("yes"), double(yes[i]) / most}, {QStringLiteral("no"), double(no[i]) / most}});
        map[QStringLiteral("bars")] = bars;
        const auto *layer = std::get_if<Layer>(&row->item);
        map[QStringLiteral("why")] = isMood ? tr("Suggested: anything above Neutral.")
            : layer && (*layer == Layer::Rain || *layer == Layer::Snow)
                ? tr("Suggested: enough to notice. NASA's figures cover a wide area and are seldom exactly zero.")
            : row->reading && row->reading->entry == Entry::Scale ? tr("Suggested: the upper half of the scale.")
                : tr("Suggested: your middle value, so that about half of the days are yes. It is never picked to make "
                     "a link look stronger.");
    } else if (isYesNo) {
        map[QStringLiteral("why")] = row->layer.course.lastsThroughOneMissed()
            ? tr("This is taken about once a week, so one skipped, missed or late dose still counts as taken. Days before "
                 "the first dose, and from the second missed dose in a row, count as not taken.")
            : row->layer.course.asNeeded
            ? tr("Apple Health has this as taken when needed, so a dose counts for its own day. A day without one is "
                 "not taken, and never missed.")
            : !row->layer.course.days.empty()
            ? tr("A dose counts until the next one is due. Days before the first dose, and after a skipped or missed one, "
                 "count as not taken.")
            : tr("This was logged as yes or no, so there is no line to set.");
    }

    int yes = 0;
    int no = 0;
    for (auto it = row->days.lower_bound(m_from); it != row->days.end() && !(m_to < it->first); ++it)
        ++(it->second ? yes : no);
    map[QStringLiteral("count")] = (text.namesDays() ? tr("In these dates: %2 %1 and %4 %3.")
                                                    : tr("In these dates: %1 on %2 days, %3 on %4."))
                                       .arg(text.midSentence(text.name(true))).arg(yes)
                                       .arg(text.midSentence(text.name(false))).arg(no);
    return map;
}

YesRule YesNoModel::savedRule() const
{
    const Project *project = m_project();
    const auto item = itemFromKey(m_editing.toStdString());
    if (!project || !item)
        return {};
    if (const auto *id = std::get_if<std::string>(&*item)) {
        const DataSet *set = project->find(*id);
        return set ? set->reading.yes : YesRule();
    }
    const auto it = project->yesRules.find(std::get<Layer>(*item));
    return it == project->yesRules.end() ? YesRule() : it->second;
}

bool YesNoModel::saveRule(const YesRule &rule)
{
    const auto item = itemFromKey(m_editing.toStdString());
    if (!m_project() || !item)
        return false;
    Project project = *m_project();
    if (const auto *id = std::get_if<std::string>(&*item)) {
        for (DataSet &set : project.dataSets) {
            if (set.id == *id)
                set.reading.yes = rule;
        }
    } else {
        project.yesRules[std::get<Layer>(*item)] = rule;
    }
    return m_save(project);
}

void YesNoModel::tryFrom(double from)
{
    if (!edited() || (m_tried && *m_tried == from))
        return;
    m_tried = from;
    read();
    compare();
    emit changed();
    emit picked();
}

void YesNoModel::saveFrom(double from)
{
    if (!edited())
        return;
    YesRule rule = savedRule();
    rule.from = from;
    if (const auto item = itemFromKey(m_editing.toStdString()); item && std::holds_alternative<Layer>(*item)) {
        const LayerText::Shown shown = LayerText::shownAs(std::get<Layer>(*item));
        rule.from = (from - shown.offset) / shown.factor;
    }
    if (!saveRule(rule))
        refresh(); // shows what is saved
}

void YesNoModel::setBelow(bool below)
{
    YesRule rule = savedRule();
    rule.below = below;
    if (edited())
        saveRule(rule);
}

void YesNoModel::toggleWord(const QString &word)
{
    const Row *row = edited();
    if (!row)
        return;
    YesRule rule = savedRule();
    rule.words = row->rule.words;
    const std::string text = word.toStdString();
    const auto it = std::find(rule.words.begin(), rule.words.end(), text);
    if (it == rule.words.end())
        rule.words.push_back(text);
    else if (rule.words.size() > 1) // with none, nothing would count as yes
        rule.words.erase(it);
    saveRule(rule);
}

void YesNoModel::setYesName(const QString &name)
{
    YesRule rule = savedRule();
    const std::string wanted = name.simplified().toStdString();
    if (!edited() || rule.yes == wanted)
        return;
    rule.yes = wanted;
    saveRule(rule);
}

void YesNoModel::setNoName(const QString &name)
{
    YesRule rule = savedRule();
    const std::string wanted = name.simplified().toStdString();
    if (!edited() || rule.no == wanted)
        return;
    rule.no = wanted;
    saveRule(rule);
}

void YesNoModel::useSuggested()
{
    YesRule rule = savedRule();
    rule.from.reset();
    rule.below = false;
    rule.words.clear();
    if (edited())
        saveRule(rule);
}
