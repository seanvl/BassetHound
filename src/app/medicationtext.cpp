// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "medicationtext.h"

#include "afterdose.h"
#include "convert.h"
#include "link.h"
#include "words.h"
#include "yesnotext.h"

#include <QLocale>
#include <QStringList>
#include <QTime>

#include <algorithm>
#include <cmath>

using namespace basset;

namespace {
constexpr int EnoughDays = 7; // of one kind, before anything is said about them

// How the measure is spoken of.
struct Measure
{
    QString name; // "Your mood"
    QString better; // or "higher"
    QString worse;
};

Measure measureOf(const Reading &reading)
{
    if (reading.isAboutMood())
        return {MedicationText::tr("Your mood"), MedicationText::tr("better"), MedicationText::tr("worse")};
    if (reading.kind == Kind::YesNo && reading.detail == Kind::Medication)
        return {toQt(reading.name), MedicationText::tr("more often taken"), MedicationText::tr("less often taken")};
    if (reading.kind == Kind::YesNo)
        return {toQt(reading.name), MedicationText::tr("more often yes"), MedicationText::tr("less often yes")};
    return {toQt(reading.name), MedicationText::tr("higher"), MedicationText::tr("lower")};
}

struct Kinds
{
    std::vector<Pair> pairs;
    std::vector<Group> groups;
};

Kinds sorted(const DailyValues &measure, const DayKinds &kinds, Day from, Day to)
{
    Kinds result;
    result.pairs = match(measure, kinds.places, from, to).pairs;
    result.groups = byCategory(result.pairs, kinds.count);
    return result;
}

// Whether kinds of days differ, counting only those with enough days.
Answer compared(const Kinds &kinds)
{
    std::vector<Pair> pairs;
    std::copy_if(kinds.pairs.begin(), kinds.pairs.end(), std::back_inserter(pairs), [&](const Pair &pair) {
        return kinds.groups[size_t(pair.second)].days >= EnoughDays;
    });
    const auto groups = byCategory(pairs, kinds.groups.size());
    const auto present = int(std::count_if(groups.begin(), groups.end(), [](const Group &group) { return group.days > 0; }));
    if (present < 2)
        return {};
    return answer(pairs, groups);
}

bool isLink(const Answer &answer)
{
    return answer.verdict == Verdict::Link || answer.verdict == Verdict::StrongLink;
}

// The kinds of days with the highest and the lowest average.
std::pair<size_t, size_t> ends(const std::vector<Group> &groups)
{
    std::optional<size_t> most;
    std::optional<size_t> least;
    for (size_t i = 0; i < groups.size(); ++i) {
        if (groups[i].days < EnoughDays)
            continue;
        if (!most || groups[i].average > groups[*most].average)
            most = i;
        if (!least || groups[i].average < groups[*least].average)
            least = i;
    }
    return {most.value_or(0), least.value_or(0)};
}

QVariantList barsOf(const std::vector<Group> &groups, const QStringList &names, const Reading &reading)
{
    double largest = reading.kind == Kind::Mood || reading.kind == Kind::YesNo ? 1 : 0;
    for (const Group &group : groups)
        largest = std::max(largest, std::abs(group.average));
    QVariantList bars;
    for (size_t i = 0; i < groups.size(); ++i) {
        const Group &group = groups[i];
        if (group.days == 0)
            continue;
        const QString unit = toQt(reading.unit);
        const QString number = QLocale().toString(group.average, 'g', 3);
        const QString value = reading.kind == Kind::Mood ? toQt(moodLevelName(moodLevel(group.average)))
            : reading.kind == Kind::YesNo ? MedicationText::tr("%1% %2").arg(std::lround(group.average * 100)).arg(YesNoText::yesAnswer(reading))
            : unit.isEmpty() ? number : number + u' ' + unit;
        bars.append(QVariantMap{
            {QStringLiteral("name"), names[qsizetype(i)]},
            {QStringLiteral("days"), group.days == 1 ? MedicationText::tr("1 day") : MedicationText::tr("%1 days").arg(group.days)},
            {QStringLiteral("value"), value},
            {QStringLiteral("share"), largest > 0 ? group.average / largest : 0.0}});
    }
    return bars;
}

QString hourText(int hour)
{
    return QLocale().toString(QTime(hour, 0), QLocale::ShortFormat);
}

QString afterText(int minutes)
{
    const QString text = minutes < 60 ? MedicationText::tr("%1 min after").arg(minutes)
                                      : MedicationText::tr("%1 h after").arg(QLocale().toString(std::round(minutes / 6.0) / 10));
    return QString(text).replace(u' ', QChar::Nbsp); // stays on one line
}

// What the user can pick, with the one that is used now.
QVariantMap choiceOf(std::vector<int> values, int now, QString (*inWords)(int))
{
    if (std::find(values.begin(), values.end(), now) == values.end())
        values.push_back(now);
    std::sort(values.begin(), values.end());
    QVariantList numbers;
    QStringList texts;
    for (const int value : values) {
        numbers.append(value);
        texts.append(inWords(value));
    }
    return {{QStringLiteral("values"), numbers}, {QStringLiteral("texts"), texts},
            {QStringLiteral("current"), numbers.indexOf(now)}};
}

// The doses of one part of the day, as a section. Adds the answer, and what was found.
QVariantMap sectionOf(const AfterPart &part, bool isMorning, const Measure &measure, const Reading &reading,
                      std::vector<Answer> &answers, QStringList &links)
{
    std::vector<Group> groups;
    QStringList names;
    Kinds known; // without the doses that don't say how much they were
    for (const AfterAmount &amount : part.amounts) {
        groups.push_back({amount.average, amount.doses});
        names.append(amount.amounts.empty() ? MedicationText::tr("Amount not known") : toQt(inWords(amount.amounts)));
    }
    std::copy_if(part.pairs.begin(), part.pairs.end(), std::back_inserter(known.pairs),
                 [&](const Pair &pair) { return !part.amounts[size_t(pair.second)].amounts.empty(); });
    known.groups = byCategory(known.pairs, part.amounts.size());

    QVariantList bars = barsOf(groups, names, reading);
    for (qsizetype i = 0; i < bars.size(); ++i) {
        const AfterAmount &amount = part.amounts[size_t(i)];
        QVariantMap bar = bars[i].toMap();
        bar[QStringLiteral("days")] = amount.values == 1
            ? MedicationText::tr("1 mood, %1").arg(afterText(amount.minutes))
            : MedicationText::tr("%1 moods, %2").arg(amount.values).arg(afterText(amount.minutes));
        bars[i] = bar;
    }

    QString note;
    const auto several = std::count_if(known.groups.begin(), known.groups.end(), [](const Group &group) { return group.days > 0; });
    if (several < 2) {
        note = MedicationText::tr("There is only one known amount here, so there is nothing to compare.");
    } else {
        const Answer found = compared(known);
        answers.push_back(found);
        switch (found.verdict) {
        case Verdict::NotEnoughData:
            note = MedicationText::tr("Too few moods to compare the amounts yet. It takes at least 30 doses with a mood after "
                                      "them, and %1 of each amount.").arg(EnoughDays);
            break;
        case Verdict::NoClearLink:
            note = MedicationText::tr("The difference is small enough to be chance.");
            break;
        case Verdict::MayBeChance:
            note = MedicationText::tr("They did differ, but that could be chance.");
            break;
        case Verdict::Link:
        case Verdict::StrongLink: {
            note = MedicationText::tr("They differ by more than chance alone would often give.");
            const auto [most, least] = ends(known.groups);
            const auto dose = [&names](size_t place) { return QString(names[qsizetype(place)]).replace(u' ', QChar::Nbsp); };
            links.append((isMorning ? MedicationText::tr("In the hours after a morning dose, %1 was %2 on %3 than on %4.")
                                    : MedicationText::tr("In the hours after a later dose, %1 was %2 on %3 than on %4."))
                             .arg(MedicationText::tr("your mood"), measure.better, dose(most), dose(least)));
        }
        }
    }
    const QString name = toQt(reading.name);
    return {{QStringLiteral("title"), isMorning ? MedicationText::tr("%1 after a morning dose").arg(name)
                                                : MedicationText::tr("%1 after a later dose").arg(name)},
            {QStringLiteral("groups"), bars},
            {QStringLiteral("note"), note}};
}

// Which moods go with no dose, and why.
QString leftOutText(const AfterDose &after, int hours)
{
    QStringList parts;
    if (after.noDose)
        parts.append(MedicationText::tr("%1 with no dose in the %2 hours before").arg(after.noDose).arg(hours));
    if (after.wholeDay)
        parts.append(MedicationText::tr("%1 about a whole day or without a time").arg(after.wholeDay));
    if (after.sameTime)
        parts.append(MedicationText::tr("%1 at the same time as a dose").arg(after.sameTime));
    if (after.noTime)
        parts.append(MedicationText::tr("%1 near a dose that has no time").arg(after.noTime));
    if (parts.isEmpty())
        return {};
    const QString why = QLocale().createSeparatedList(parts);
    return after.leftOut() == 1 ? MedicationText::tr("1 mood is left out: %1.").arg(why)
                                : MedicationText::tr("%1 moods are left out: %2.").arg(after.leftOut()).arg(why);
}
}

QString MedicationText::whenTaken(const Course &course)
{
    if (course.isDaily())
        return tr("Days before the first dose, with a skipped dose or in a long break count as not taken.");
    if (course.asNeeded)
        return tr("Apple Health has this as taken when needed, so a dose counts for its own day. Days without one count "
                  "as not taken, and never as missed.");
    if (course.lastsThroughOneMissed())
        return tr("This is taken about once a week, so one skipped, missed or late dose still counts as taken. Days "
                  "before the first dose, and from the second missed dose in a row, count as not taken.");
    return tr("A dose counts until the next one is due, or a little longer if that one was late. Days before the "
              "first dose, and after a skipped or missed one, count as not taken.");
}

QVariantMap MedicationText::of(const Project &project, const DataSet &set, const ChartLayer &layer, const Series &series)
{
    const Course &course = layer.course;
    const Reading reading = measureReading(set);
    const DataSet &data = *project.find(std::get<std::string>(layer.item));
    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const DailyValues values = measureDays(project, set, reading);
    const Measure measure = measureOf(reading);
    const QString name = toQt(reading.name);

    // The names of the kinds of days, for the bars and inside a sentence.
    QStringList doseNames{tr("Before starting")};
    QStringList dosePlaces{tr("before you started")};
    for (const Amounts &amounts : course.doses) {
        const QString dose = amounts.empty() ? tr("Amount not known") : toQt(inWords(amounts));
        doseNames.append(dose);
        // The number stays on the same line as its unit.
        dosePlaces.append(amounts.empty() ? tr("when the amount is not known")
                                          : tr("on %1").arg(QString(dose).replace(u' ', QChar::Nbsp)));
    }
    doseNames.append(tr("Not taking it"));
    dosePlaces.append(tr("while you didn't take it"));
    const QStringList skipNames{tr("Day of a skipped dose"), tr("1 day after"), tr("2 days after"), tr("3 days after"), tr("Every other day")};
    const QStringList sinceNames{tr("Day of a dose"), tr("1 day after"), tr("2 days after"), tr("3 days after"),
                                 tr("4 days after"), tr("5 days after"), tr("6 days after"), tr("7 days or more")};

    QVariantList sections;
    const auto addSection = [&](const QString &title, const Kinds &kinds, const QStringList &names) {
        const QVariantList bars = barsOf(kinds.groups, names, reading);
        if (bars.size() > 1)
            sections.append(QVariantMap{{QStringLiteral("title"), title}, {QStringLiteral("groups"), bars}});
    };

    std::vector<Answer> answers;
    QStringList links; // what was found, in whole sentences
    // First whether it was taken at all, and then how much.
    const Kinds taking = sorted(values, byTaken(course, from, to), from, to);
    answers.push_back(compared(taking));
    if (isLink(answers.back())) {
        const bool isBetter = taking.groups[0].average > taking.groups[1].average;
        links.append(tr("%1 was %2 while you took %3 than while you didn't.")
                         .arg(measure.name, isBetter ? measure.better : measure.worse, layer.name));
    }
    addSection(tr("%1 when taken and not taken").arg(name), taking, {tr("Taken"), tr("Not taken")});

    if (layer.hasSeveralDoses()) {
        const Kinds doses = sorted(values, byDose(course, from, to), from, to);
        const Answer found = compared(doses);
        answers.push_back(found);
        if (isLink(found)) {
            const auto [most, least] = ends(doses.groups);
            links.append(tr("%1 was %2 %3 than %4.").arg(measure.name, measure.better,
                                                         dosePlaces[qsizetype(most)], dosePlaces[qsizetype(least)]));
        }
        addSection(tr("%1 at each dose").arg(name), doses, doseNames);
    }

    // The day of a skipped dose and the two after it, against all other days.
    const Kinds skips = sorted(values, bySkip(course, from, to), from, to);
    Kinds around = skips;
    for (Pair &pair : around.pairs)
        pair.second = pair.second <= 2 ? 1 : 0;
    around.groups = byCategory(around.pairs, 2);
    const bool hasSkips = std::any_of(skips.pairs.begin(), skips.pairs.end(), [](const Pair &pair) { return pair.second < 4; });
    bool skipLink = false;
    if (hasSkips) {
        const Answer found = compared(around);
        answers.push_back(found);
        skipLink = isLink(found);
        if (skipLink)
            links.append(tr("%1 was %2 around skipped doses than on other days.")
                             .arg(measure.name, around.groups[1].average < around.groups[0].average ? measure.worse : measure.better));
        addSection(tr("%1 around a skipped dose").arg(name), skips, skipNames);
    }

    // The days between doses, when there are any.
    if (!course.isDaily() && !course.asNeeded) {
        const Kinds since = sorted(values, byDaysSince(course, from, to), from, to);
        const Answer found = compared(since);
        answers.push_back(found);
        if (isLink(found)) {
            const auto [most, least] = ends(since.groups);
            const auto place = [&](size_t days) {
                return days == 0 ? tr("on the day of a dose") : days == 1 ? tr("1 day after a dose")
                    : days == 7 ? tr("7 days or more after a dose") : tr("%1 days after a dose").arg(days);
            };
            links.append(tr("%1 was %2 %3 than %4.").arg(measure.name, measure.better, place(most), place(least)));
        }
        addSection(tr("%1 by days since the last dose").arg(name), since, sinceNames);
    }

    // The hours after a dose, where the records have times.
    const AfterChoices &choices = data.reading.medication.after;
    const AfterDose after = reading.isAboutMood() ? afterDose(set, reading, data, choices, from, to) : AfterDose();
    QVariantMap afterMap;
    if (after.isPossible) {
        QVariantList parts;
        if (!after.morning.amounts.empty())
            parts.append(sectionOf(after.morning, true, measure, reading, answers, links));
        if (!after.later.amounts.empty())
            parts.append(sectionOf(after.later, false, measure, reading, answers, links));
        if (parts.isEmpty())
            parts.append(QVariantMap{{QStringLiteral("title"), tr("%1 after a dose").arg(name)},
                                     {QStringLiteral("groups"), QVariantList()},
                                     {QStringLiteral("note"), tr("No mood in these dates goes with a dose.")}});
        afterMap = {{QStringLiteral("sections"), parts},
                    {QStringLiteral("leftOut"), leftOutText(after, choices.hours)},
                    {QStringLiteral("hours"), choiceOf({4, 8, 12, 24}, choices.hours,
                                                       [](int hours) { return hours == 1 ? tr("1 hour") : tr("%1 hours").arg(hours); })},
                    {QStringLiteral("morningUntil"), choiceOf({10, 12, 14, 16}, choices.morningUntil, hourText)}};
    }

    QString verdict;
    QString sentence;
    QString more;
    const auto strongest = [&](Verdict wanted) {
        return std::any_of(answers.begin(), answers.end(), [wanted](const Answer &one) { return one.verdict == wanted; });
    };
    if (!links.isEmpty()) {
        verdict = strongest(Verdict::StrongLink) ? tr("There is a strong link") : tr("There is a link");
        sentence = links.takeFirst();
        links.append(tr("Your records show when this happened, not why."));
        if (skipLink)
            links.append(tr("A hard day can also be the reason a dose was skipped."));
        more = links.join(u' ');
    } else if (strongest(Verdict::MayBeChance)) {
        verdict = tr("Could be chance");
        sentence = tr("%1 did differ with %2, but that could be chance.").arg(measure.name, layer.name);
        more = tr("One of them changed slowly here, and a slow change often falls together with something that has nothing "
                  "to do with it. A longer time range can make it clearer.");
    } else if (strongest(Verdict::NoClearLink)) {
        verdict = tr("No clear link");
        sentence = tr("No clear link between %1 and %2.").arg(layer.name, reading.isAboutMood() ? tr("your mood") : name);
        more = tr("That is worth knowing too: in these dates, the differences below are small enough to be chance.");
    } else {
        verdict = tr("Not enough data");
        sentence = tr("Not enough days to say yet.");
        more = tr("There have to be at least 30 days to compare, with %1 or more of each kind, such as before and after you "
                  "started. Try a longer time range, or keep recording.").arg(EnoughDays);
    }

    int taken = 0;
    int skipped = 0;
    for (const auto &[day, dose] : course.days) {
        if (day < from || to < day)
            continue;
        taken += dose.taken;
        skipped += dose.skipped;
    }
    const auto unmarked = int(std::count_if(course.unmarked.begin(), course.unmarked.end(),
                                            [&](Day day) { return !(day < from) && !(to < day); }));

    const QLocale locale;
    const auto date = [&locale](Day day) { return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy")); };
    const auto recorded = int(std::count_if(series.values.begin(), series.values.end(), [](const auto &value) { return value.has_value(); }));
    QStringList how;
    how.append(tr("Each day with a record of %1 is put in a group, and the bars are the averages of the groups.").arg(name));
    how.append(whenTaken(course));
    if (!course.due.empty())
        how.append(tr("When a dose was due comes from the schedule in Apple Health."));
    how.append(tr("Several doses in one day are one daily total. A skipped dose is never counted as a smaller one."));
    if (hasSkips)
        how.append(tr("The day of a skipped dose and the two days after it are compared with all other days."));
    if (after.isPossible)
        how.append(tr("After a dose, each mood with a time goes with the last dose taken before it, if that was at most %1 hours "
                      "earlier. Doses less than 5 minutes apart are one dose, and moods after the same dose count as one, their "
                      "average. Morning doses, from %2 to %3, are never compared with later ones.")
                       .arg(choices.hours).arg(hourText(AfterChoices::MorningFrom), hourText(choices.morningUntil)));
    how.append(tr("Only groups with at least %1 days are compared, and a link has to be larger than chance alone would often give.").arg(EnoughDays));
    how.append(tr("Based on %1 days from %2 to %3.").arg(recorded).arg(date(from), date(to)));
    if (unmarked)
        how.append(tr("A day without a record of %1 is never counted as skipped, unless you say so.").arg(layer.name));

    const Unmarked as = data.reading.medication.unmarked;
    return {{QStringLiteral("verdict"), verdict},
            {QStringLiteral("sentence"), sentence},
            {QStringLiteral("more"), more},
            {QStringLiteral("fromMiddle"), reading.kind == Kind::Mood},
            {QStringLiteral("how"), how.join(u' ')},
            {QStringLiteral("medication"),
             QVariantMap{{QStringLiteral("name"), layer.name},
                         {QStringLiteral("several"), layer.hasSeveralDoses()},
                         {QStringLiteral("byDose"), layer.byDose},
                         {QStringLiteral("taken"), taken},
                         {QStringLiteral("skipped"), skipped},
                         {QStringLiteral("unmarked"), unmarked},
                         {QStringLiteral("unmarkedAs"), int(as)},
                         {QStringLiteral("sections"), sections},
                         {QStringLiteral("after"), afterMap}}}};
}
