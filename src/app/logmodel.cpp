// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "logmodel.h"

#include "convert.h"
#include "medication.h"
#include "importfile.h"
#include "text.h"
#include "yesno.h"
#include "yesnotext.h"

#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <cmath>

using namespace basset;

namespace {
constexpr int EntriesAtOnce = 50;
constexpr int MinutesInDay = 24 * 60;

// The user's own way to write a date, but always with all four digits of the year.
QString dateFormat()
{
    QString format = QLocale().dateFormat(QLocale::ShortFormat);
    if (!format.contains(QStringLiteral("yyyy")))
        format.replace(QStringLiteral("yy"), QStringLiteral("yyyy"));
    return format;
}

QString dateText(Day day)
{
    return QLocale().toString(toQt(day), dateFormat());
}

QString timeText(const When &when)
{
    return when.isWholeDay() ? QString()
                             : QLocale().toString(QTime::fromMSecsSinceStartOfDay(when.milliseconds), QLocale::ShortFormat);
}

bool isMoodName(const QString &name)
{
    return containsAny(lower(name.toStdString()), {"mood", "feeling", "valence"});
}

QString wayOf(const Reading &reading)
{
    if (const auto detail = detailOf(reading)) {
        return *detail == Detail::YesNo ? QStringLiteral("yesno")
            : *detail == Detail::Levels ? QStringLiteral("levels") : QStringLiteral("scale");
    }
    return reading.kind == Kind::Category || reading.kind == Kind::Medication ? QStringLiteral("words")
        : reading.kind == Kind::Note      ? QStringLiteral("note") : QStringLiteral("number");
}

std::optional<Detail> detailFrom(const QString &way)
{
    return way == QStringLiteral("yesno") ? std::optional(Detail::YesNo)
        : way == QStringLiteral("levels") ? std::optional(Detail::Levels)
        : way == QStringLiteral("scale")  ? std::optional(Detail::Scale) : std::nullopt;
}

// What there is to pick from, where that is a short list.
QStringList optionsOf(const DataSet &set)
{
    QStringList options;
    const QString way = wayOf(set.reading);
    if (way == QStringLiteral("levels")) {
        for (int level = -3; level <= 3; ++level)
            options.append(toQt(moodLevelName(level)));
    } else if (way == QStringLiteral("scale")) {
        for (double step = set.reading.low; step <= set.reading.high; ++step)
            options.append(QString::number(step));
    } else if (way == QStringLiteral("words")) {
        constexpr size_t MostWords = 12;
        std::vector<std::string> words;
        dailyWords(set.records, words);
        for (size_t i = words.size() > MostWords ? words.size() - MostWords : 0; i < words.size(); ++i)
            options.append(toQt(words[i]));
        // Skipping a dose is as easy to log as taking one.
        if (set.reading.kind == Kind::Medication) {
            options.removeIf([&](const QString &word) {
                const auto dose = readDose(word.toStdString(), set.reading);
                return !dose || dose->skipped;
            });
            if (options.isEmpty())
                options.append(LogModel::tr("taken"));
            options.append(LogModel::tr("skipped"));
        }
    }
    return options;
}

// Whether a new entry can be added to what the day has.
bool canAddUp(const Reading &reading)
{
    return reading.kind == Kind::Number && reading.entry != Entry::Scale
        && (combineOf(reading) == Combine::Total || (reading.combine == Combine::Average && addsUp(reading).value_or(false)));
}

// The entries that a new one could be meant to replace: those at the same time, and for
// amounts also a total for the whole day, or all of the day when the new one is for that.
std::vector<size_t> inTheWay(const DataSet &set, const When &when)
{
    if (!canAddUp(set.reading))
        return entriesAt(set, when);
    std::vector<size_t> places;
    for (size_t i = 0; i < set.records.size(); ++i) {
        const When &other = set.records[i].when;
        if (other.day == when.day && (when.isWholeDay() || other.isWholeDay() || other == when))
            places.push_back(i);
    }
    return places;
}

QString withUnit(const Reading &reading, double value)
{
    const QString number = QLocale().toString(value, 'g', 10);
    return reading.unit.empty() ? number : number + u' ' + toQt(reading.unit);
}

QVariantList waysOf(const DataSet &set)
{
    const auto now = detailOf(set.reading);
    QVariantList ways;
    if (!now)
        return ways;
    DataSet scale = set;
    changeTo(scale, Detail::Scale);
    const QLocale locale;
    for (const Detail detail : {Detail::YesNo, Detail::Levels, Detail::Scale}) {
        if (!canChangeTo(set, detail))
            continue;
        const QString name = detail == Detail::YesNo ? LogModel::tr("Yes or no")
            : detail == Detail::Levels ? LogModel::tr("Seven levels")
                                       : LogModel::tr("%1 to %2").arg(locale.toString(scale.reading.low), locale.toString(scale.reading.high));
        const QString way = detail == Detail::YesNo ? QStringLiteral("yesno")
            : detail == Detail::Levels ? QStringLiteral("levels") : QStringLiteral("scale");
        ways.append(QVariantMap{{QStringLiteral("way"), way}, {QStringLiteral("name"), name},
                                {QStringLiteral("chosen"), *now == detail}});
    }
    return ways.size() > 1 ? ways : QVariantList();
}
}

LogModel::LogModel(std::function<const Project *()> project, std::function<bool(const Project &)> save, QObject *parent)
    : QObject(parent)
    , m_project(std::move(project))
    , m_save(std::move(save))
    , m_clock([] { return QDateTime::currentDateTime(); })
    , m_most(EntriesAtOnce)
{
}

const DataSet *LogModel::find(const QString &key) const
{
    const Project *project = m_project();
    return project ? project->find(key.toStdString()) : nullptr;
}

When LogModel::now() const
{
    const QDateTime now = m_clock();
    const int minutes = now.time().msecsSinceStartOfDay() / 60000;
    return {fromQt(now.date()), std::min(minutes, MinutesInDay - 1) * 60000};
}

QString LogModel::date() const
{
    return m_when || !m_dateError.isEmpty() || !m_timeError.isEmpty() ? m_date : dateText(now().day);
}

QString LogModel::time() const
{
    return m_when || !m_dateError.isEmpty() || !m_timeError.isEmpty() ? m_time : timeText(now());
}

std::optional<When> LogModel::readWhen(const QString &date, const QString &time, QString &dateError, QString &timeError) const
{
    dateError.clear();
    timeError.clear();
    const QLocale locale;
    const QString format = dateFormat();
    std::optional<Day> day;
    if (const QDate own = locale.toDate(date.simplified(), format); own.isValid()) {
        day = fromQt(own);
    } else {
        const DateOrder order = format.indexOf(u'M') < format.indexOf(u'd') ? DateOrder::MonthFirst : DateOrder::DayFirst;
        const auto reading = basset::readWhen(date.toStdString(), order);
        if (reading.result == WhenReading::Read && reading.when.isWholeDay())
            day = reading.when.day;
    }
    const When present = now();
    if (!day)
        dateError = tr("Type a date, such as %1.").arg(dateText(present.day));
    else if (present.day < *day)
        dateError = tr("This day has not come yet. Type today's date or an earlier one.");

    int milliseconds = When::WholeDay;
    if (const QString typed = time.simplified(); !typed.isEmpty()) {
        const QTime own = locale.toTime(time.trimmed(), QLocale::ShortFormat);
        const auto read = own.isValid() ? std::optional(own.msecsSinceStartOfDay()) : readTime(typed.toStdString());
        if (!read)
            timeError = tr("Type a time, such as %1, or leave it empty for the whole day.").arg(timeText(present));
        else
            milliseconds = *read;
    }
    if (!dateError.isEmpty() || !timeError.isEmpty())
        return std::nullopt;
    if (*day == present.day && milliseconds > present.milliseconds) {
        timeError = tr("This time has not come yet. Type an earlier one, or leave it empty for the whole day.");
        return std::nullopt;
    }
    return When{*day, milliseconds};
}

void LogModel::setWhen(const QString &date, const QString &time)
{
    m_date = date;
    m_time = time;
    m_when = readWhen(date, time, m_dateError, m_timeError);
    m_saved.reset();
    emit whenChanged();
    emit changed();
}

void LogModel::useNow()
{
    m_when.reset();
    m_dateError.clear();
    m_timeError.clear();
    emit whenChanged();
}

QString LogModel::shown(const When &when) const
{
    const Day today = now().day;
    const QString day = when.day == today ? tr("today")
        : when.day.number() == today.number() - 1 ? tr("yesterday")
        : QLocale().toString(toQt(when.day), when.day.year() == today.year() ? QStringLiteral("ddd, MMM d")
                                                                            : QStringLiteral("MMM d, yyyy"));
    return when.isWholeDay() ? day : tr("%1 at %2").arg(day, timeText(when));
}

QString LogModel::shown(const Reading &reading, const std::string &text)
{
    if (const auto word = readYesNoWord(text); word && (reading.kind == Kind::YesNo || reading.canBeCharted()))
        return *word ? YesNoText::yesAnswer(reading) : YesNoText::noAnswer(reading);
    if (reading.kind == Kind::YesNo && !reading.detail) {
        if (const auto answer = readYesNo(text))
            return *answer ? YesNoText::yesAnswer(reading) : YesNoText::noAnswer(reading);
    }
    // A health app keeps moods as numbers from -1 to 1, which say little to a person.
    if (const auto mood = reading.isAboutMood() && reading.low == -1 && reading.high == 1 ? reading.number(text)
                                                                                         : std::nullopt) {
        if (reading.kind == Kind::Mood)
            return toQt(moodLevelName(moodLevel(*mood)));
        return reading.value(text) == 1 ? YesNoText::yesAnswer(reading) : YesNoText::noAnswer(reading);
    }
    return reading.kind == Kind::Number && !reading.unit.empty() ? toQt(text) + u' ' + toQt(reading.unit) : toQt(text);
}

QVariantList LogModel::things() const
{
    QVariantList list;
    const Project *project = m_project();
    if (!project)
        return list;
    // The main measure first, then what was started here, then what came from files.
    std::vector<const DataSet *> sets;
    for (const DataSet &set : project->dataSets) {
        if (set.reading.kind != Kind::LeaveOut)
            sets.push_back(&set);
    }
    const auto rank = [main = project->mainMeasure()](const DataSet *set) {
        return set == main ? 0 : set->source.empty() ? 1 : 2;
    };
    std::stable_sort(sets.begin(), sets.end(), [&](const DataSet *a, const DataSet *b) { return rank(a) < rank(b); });

    for (const DataSet *set : sets) {
        const QString key = toQt(set->id);
        const Reading &reading = set->reading;
        QString last;
        if (!set->records.empty()) {
            const Record &record = set->records.back();
            last = tr("Last: %1, %2").arg(shown(reading, shortened(simplified(record.text), 60)), shown(record.when));
        }
        const bool isSaved = m_saved && m_saved->key == key;
        list.append(QVariantMap{
            {QStringLiteral("key"), key}, {QStringLiteral("name"), toQt(reading.name)},
            {QStringLiteral("way"), wayOf(reading)}, {QStringLiteral("yes"), YesNoText::yesAnswer(reading)},
            {QStringLiteral("no"), YesNoText::noAnswer(reading)}, {QStringLiteral("options"), optionsOf(*set)},
            {QStringLiteral("unit"), toQt(reading.unit)}, {QStringLiteral("last"), last},
            {QStringLiteral("error"), m_errorKey == key ? m_error : QString()},
            {QStringLiteral("saved"), isSaved ? m_saved->text : QString()},
            {QStringLiteral("canUndo"), isSaved && m_saved->canUndo}, {QStringLiteral("ways"), waysOf(*set)}});
    }
    return list;
}

std::optional<std::string> LogModel::textFor(const Reading &reading, const QString &value, QString &error)
{
    const QString typed = value.trimmed();
    if (reading.kind == Kind::Note || reading.kind == Kind::Category) {
        if (typed.isEmpty())
            error = tr("Type something first.");
        else
            return (reading.kind == Kind::Note ? typed : typed.simplified()).toStdString();
        return std::nullopt;
    }
    if (reading.kind == Kind::Medication) {
        // The two words are saved in English, whatever language the screen is in.
        const std::string text = typed == tr("taken") ? "taken" : typed == tr("skipped") ? "skipped" : typed.simplified().toStdString();
        if (readDose(text, reading))
            return text;
        error = tr("Type a dose, such as 20 mg, taken or skipped.");
        return std::nullopt;
    }
    // Someone may type 7,5 or 7.5, whatever the file used. It is kept the way the rest is.
    if (reading.canBeCharted() || reading.detail) {
        bool isNumber = false;
        double number = QLocale().toDouble(typed, &isNumber);
        if (!isNumber)
            number = QLocale::c().toDouble(typed, &isNumber);
        if (isNumber && std::isfinite(number)) {
            std::string text = plain(number);
            if (reading.decimalComma)
                std::replace(text.begin(), text.end(), '.', ',');
            if (reading.value(text))
                return text;
            error = tr("Type a number from %1 to %2.")
                        .arg(QLocale().toString(reading.low), QLocale().toString(reading.high));
            return std::nullopt;
        }
        if (readYesNoWord(typed.toStdString()) && detailOf(reading))
            return typed.toStdString(); // from when it was a yes or no
    }
    if (const std::string text = typed.toStdString(); reading.kind != Kind::Number && reading.value(text))
        return text;
    error = reading.kind == Kind::YesNo ? tr("Choose one of the two.")
        : reading.kind == Kind::Mood    ? tr("Choose a level, such as %1.").arg(toQt(moodLevelName(1)))
                                        : tr("Type a number, such as 7.5.");
    return std::nullopt;
}

bool LogModel::log(const QString &key, const QString &value)
{
    m_saved.reset();
    m_conflict.reset();
    m_errorKey = key;
    m_error.clear();
    const DataSet *set = find(key);
    if (!set)
        return false;
    const auto text = textFor(set->reading, value, m_error);
    if (text && (!m_dateError.isEmpty() || !m_timeError.isEmpty()))
        m_error = tr("Correct the date or time at the top first.");
    if (!text || !m_error.isEmpty()) {
        emit changed();
        return false;
    }
    const Record record{m_when.value_or(now()), *text};
    if (set->reading.kind != Kind::Note) {
        const auto places = inTheWay(*set, record.when);
        const auto isSame = [&](size_t place) {
            const std::string &old = set->records[place].text;
            return old == record.text || (set->reading.value(old) && set->reading.value(old) == set->reading.value(record.text));
        };
        // The same amount again can be a second coffee, so that is a question.
        if (!canAddUp(set->reading) && std::any_of(places.begin(), places.end(), isSame)) {
            m_saved = Saved{key, tr("You already logged %1 for %2.").arg(shown(set->reading, *text), shown(record.when)), record};
            emit changed();
            return true;
        }
        if (!places.empty()) {
            m_conflict = {key, record};
            emit changed();
            return false;
        }
    }
    return put(key, record, Put::Next);
}

bool LogModel::put(const QString &key, const Record &record, Put how)
{
    Project project = *m_project();
    for (DataSet &set : project.dataSets) {
        if (toQt(set.id) != key)
            continue;
        Saved saved{key, tr("Saved: %1, %2.").arg(shown(set.reading, shortened(simplified(record.text), 60)), shown(record.when)),
                    record};
        saved.canUndo = true;
        auto places = how == Put::Instead ? inTheWay(set, record.when) : std::vector<size_t>();
        if (!canAddUp(set.reading) && places.size() > 1)
            places.erase(places.begin(), places.end() - 1);
        for (; !places.empty(); places.pop_back()) {
            saved.before.push_back(set.records[places.back()]);
            deleteEntry(set, places.back());
        }
        if (how == Put::AddUp && combineOf(set.reading) != Combine::Total) {
            saved.combine = set.reading.combine;
            set.reading.combine = Combine::Total;
        }
        addEntry(set, record);
        // What the day comes to, so that it is no surprise on the chart.
        const auto sameDay = std::count_if(set.records.begin(), set.records.end(),
                                           [&](const Record &other) { return other.when.day == record.when.day; });
        const Combine combine = combineOf(set.reading);
        if (set.reading.kind == Kind::Number && sameDay > 1 && (combine == Combine::Total || combine == Combine::Average)) {
            const double value = daily(set.records, set.reading).at(record.when.day);
            saved.text += u' ' + (combine == Combine::Total ? tr("That day adds up to %1.") : tr("The average of that day is %1."))
                                     .arg(withUnit(set.reading, value));
        }
        const bool done = m_save(project);
        if (done)
            m_saved = saved;
        emit changed();
        emit whenChanged(); // time has passed
        return done;
    }
    return false;
}

QVariantMap LogModel::conflict() const
{
    const DataSet *set = m_conflict ? find(m_conflict->first) : nullptr;
    if (!set)
        return {};
    const auto places = inTheWay(*set, m_conflict->second.when);
    if (places.empty())
        return {};
    if (canAddUp(set->reading)) {
        Reading adding = set->reading;
        adding.combine = Combine::Total;
        std::vector<Record> records;
        for (const size_t place : places)
            records.push_back(set->records[place]);
        const Day day = m_conflict->second.when.day;
        const auto sum = [&](const std::vector<Record> &of) {
            const DailyValues days = daily(of, adding);
            return days.empty() ? 0.0 : days.at(day);
        };
        std::vector<Record> all;
        std::copy_if(set->records.begin(), set->records.end(), std::back_inserter(all),
                     [&](const Record &record) { return record.when.day == day; });
        all.push_back(m_conflict->second);
        return {{QStringLiteral("name"), toQt(set->reading.name)},
                {QStringLiteral("when"), shown(places.size() == 1 ? records[0].when : When{day, When::WholeDay})},
                {QStringLiteral("old"), withUnit(adding, sum(records))},
                {QStringLiteral("new"), shown(set->reading, m_conflict->second.text)},
                {QStringLiteral("adds"), true},
                {QStringLiteral("together"), withUnit(adding, sum(all))}};
    }
    return {{QStringLiteral("name"), toQt(set->reading.name)},
            {QStringLiteral("when"), shown(m_conflict->second.when)},
            {QStringLiteral("old"), shown(set->reading, set->records[places.back()].text)},
            {QStringLiteral("new"), shown(set->reading, m_conflict->second.text)}};
}

void LogModel::settle(bool useNew)
{
    if (!m_conflict)
        return;
    const auto [key, record] = *m_conflict;
    m_conflict.reset();
    if (useNew)
        put(key, record, Put::Instead);
    else
        emit changed();
}

void LogModel::addToDay()
{
    if (!m_conflict)
        return;
    const auto [key, record] = *m_conflict;
    m_conflict.reset();
    put(key, record, Put::AddUp);
}

void LogModel::undo()
{
    if (!m_saved || !m_saved->canUndo || !find(m_saved->key))
        return;
    Project project = *m_project();
    const auto it = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                 [&](const DataSet &set) { return toQt(set.id) == m_saved->key; });
    const auto is = [](const Record &record) {
        return [&record](const Record &other) { return other.when == record.when && other.text == record.text; };
    };
    const auto last = std::find_if(it->records.rbegin(), it->records.rend(), is(m_saved->record));
    if (last == it->records.rend())
        return;
    it->records.erase(std::next(last).base());
    for (const Record &before : m_saved->before) {
        const auto old = std::find_if(it->replaced.rbegin(), it->replaced.rend(), is(before));
        if (old != it->replaced.rend())
            it->replaced.erase(std::next(old).base());
        addEntry(*it, before);
    }
    if (m_saved->combine)
        it->reading.combine = *m_saved->combine;
    if (m_saved->isNew && it->records.empty() && it->replaced.empty()) {
        if (project.mainSet == it->id)
            project.mainSet.clear();
        project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), ChartItem(it->id)), project.layers.end());
        project.dataSets.erase(it);
    }
    if (m_save(project))
        m_saved.reset();
    emit changed();
}

QStringList LogModel::answersFor(const QString &name)
{
    Reading reading;
    reading.kind = Kind::YesNo;
    if (isMoodName(name))
        reading.detail = Kind::Mood;
    return {YesNoText::yesAnswer(reading), YesNoText::noAnswer(reading)};
}

bool LogModel::addsUp(const QString &name, const QString &unit)
{
    Reading reading;
    reading.name = name.toStdString();
    reading.unit = unit.toStdString();
    return basset::addsUp(reading).value_or(true); // most of what is logged by hand is an amount
}

bool LogModel::create(const QString &name, const QString &way, const QString &unit, const QString &value,
                      bool addUp)
{
    m_newNameError.clear();
    m_newValueError.clear();
    m_saved.reset();
    m_error.clear();
    const Project *before = m_project();
    if (!before)
        return false;
    const QString wanted = name.simplified();
    if (wanted.isEmpty())
        m_newNameError = tr("Type a name, such as Mood or Coffee.");
    for (const DataSet &set : before->dataSets) {
        if (toQt(set.reading.name).compare(wanted, Qt::CaseInsensitive) == 0)
            m_newNameError = tr("This project already has something called %1. Type a different name.").arg(toQt(set.reading.name));
    }

    DataSet set;
    set.id = newId();
    set.reading.name = wanted.toStdString();
    const bool isMood = isMoodName(wanted);
    if (way == QStringLiteral("yesno") || way == QStringLiteral("scale")) {
        set.reading.kind = Kind::YesNo;
        set.reading.combine = Combine::Last; // a later answer on the same day corrects the first
        if (isMood)
            set.reading.detail = Kind::Mood;
        if (way == QStringLiteral("scale")) {
            changeTo(set, Detail::Scale);
            set.reading.combine = Combine::Average;
        }
    } else if (way == QStringLiteral("note")) {
        set.reading.kind = Kind::Note;
    } else {
        set.reading.unit = unit.simplified().toStdString();
        set.reading.combine = addUp ? Combine::Total : Combine::Average;
    }
    const auto text = textFor(set.reading, value, m_newValueError);
    if (text && (!m_dateError.isEmpty() || !m_timeError.isEmpty()))
        m_newValueError = tr("Correct the date or time at the top first.");
    if (!m_newNameError.isEmpty() || !m_newValueError.isEmpty()) {
        emit changed();
        return false;
    }

    const Record record{m_when.value_or(now()), *text};
    addEntry(set, record);
    Project project = *before;
    const bool isMain = !project.mainMeasure() && set.reading.canBeMain();
    if (isMain)
        project.mainSet = set.id; // what was started first stays the main measure
    const Saved saved{toQt(set.id), tr("Saved: %1, %2.").arg(shown(set.reading, shortened(simplified(record.text), 60)), shown(record.when)),
                      record, {}, {}, true, true};
    project.dataSets.push_back(std::move(set));
    // On the chart at once, as long as it also fits on a phone's.
    constexpr size_t FewLayers = 3;
    const ChartItem item = project.dataSets.back().id;
    if (!isMain && project.canShow(item) && project.shownLayers().size() < FewLayers)
        project.layers.push_back(item);
    const bool done = m_save(project);
    if (done)
        m_saved = saved;
    emit changed();
    emit whenChanged();
    return done;
}

void LogModel::setWay(const QString &key, const QString &way)
{
    const auto detail = detailFrom(way);
    if (!detail || !find(key))
        return;
    Project project = *m_project();
    for (DataSet &set : project.dataSets) {
        if (toQt(set.id) == key)
            changeTo(set, *detail);
    }
    m_error.clear();
    m_save(project);
    emit changed();
}

bool LogModel::list(const QString &key)
{
    if (!find(key))
        return false;
    m_listed = key;
    m_most = EntriesAtOnce;
    emit changed();
    return true;
}

QString LogModel::listed() const
{
    const DataSet *set = find(m_listed);
    return set ? toQt(set->reading.name) : QString();
}

QVariantList LogModel::entries() const
{
    QVariantList list;
    const DataSet *set = find(m_listed);
    if (!set)
        return list;
    for (size_t place = set->records.size(); place-- > 0 && list.size() < m_most;) {
        const Record &record = set->records[place];
        list.append(QVariantMap{{QStringLiteral("place"), int(place)}, {QStringLiteral("when"), shown(record.when)},
                                {QStringLiteral("value"), shown(set->reading, shortened(simplified(record.text), 80))}});
    }
    return list;
}

int LogModel::moreEntries() const
{
    const DataSet *set = find(m_listed);
    return set ? std::max(0, int(set->records.size()) - m_most) : 0;
}

void LogModel::showMore()
{
    m_most += EntriesAtOnce * 4;
    emit changed();
}

QVariantMap LogModel::entry(int place) const
{
    const DataSet *set = find(m_listed);
    if (!set || place < 0 || size_t(place) >= set->records.size())
        return {};
    const Record &record = set->records[size_t(place)];
    const auto word = set->reading.kind == Kind::YesNo && !set->reading.detail ? readYesNo(record.text) : readYesNoWord(record.text);
    const bool isAnswer = word && (set->reading.kind == Kind::YesNo || detailOf(set->reading));
    return {{QStringLiteral("date"), dateText(record.when.day)},
            {QStringLiteral("time"), timeText(record.when)},
            {QStringLiteral("way"), isAnswer ? QStringLiteral("yesno") : wayOf(set->reading)},
            {QStringLiteral("value"), isAnswer ? *word ? QStringLiteral("yes") : QStringLiteral("no") : toQt(record.text)},
            {QStringLiteral("shown"), shown(set->reading, shortened(simplified(record.text), 80))},
            {QStringLiteral("yes"), YesNoText::yesAnswer(set->reading)},
            {QStringLiteral("no"), YesNoText::noAnswer(set->reading)},
            {QStringLiteral("unit"), toQt(set->reading.unit)}};
}

QVariantMap LogModel::correct(int place, const QString &date, const QString &time, const QString &value)
{
    const DataSet *set = find(m_listed);
    if (!set || place < 0 || size_t(place) >= set->records.size())
        return {};
    const Record &old = set->records[size_t(place)];
    // What was not touched stays exactly as it was, with seconds and all.
    const QVariantMap before = entry(place);
    const bool sameWhen = date == before[QStringLiteral("date")].toString() && time == before[QStringLiteral("time")].toString();
    const bool sameValue = value == before[QStringLiteral("value")].toString();
    if (sameWhen && sameValue)
        return {};
    QString dateError;
    QString timeError;
    QString valueError;
    const auto when = sameWhen ? std::optional(old.when) : readWhen(date, time, dateError, timeError);
    const auto text = sameValue ? std::optional(old.text) : textFor(set->reading, value, valueError);
    if (when && !sameWhen && set->reading.kind != Kind::Note && !canAddUp(set->reading)) {
        const auto there = entriesAt(*set, *when);
        if (std::any_of(there.begin(), there.end(), [&](size_t other) { return other != size_t(place); }))
            timeError = tr("There is another entry at that time. Correct or delete that one instead.");
    }
    QVariantMap errors;
    for (const auto &[name, error] : {std::pair("date", dateError), std::pair("time", timeError), std::pair("value", valueError)}) {
        if (!error.isEmpty())
            errors[QLatin1String(name)] = error;
    }
    if (!errors.isEmpty())
        return errors;
    Project project = *m_project();
    for (DataSet &changed : project.dataSets) {
        if (toQt(changed.id) == m_listed)
            correctEntry(changed, size_t(place), {*when, *text});
    }
    m_saved.reset();
    if (!m_save(project))
        errors[QStringLiteral("value")] = tr("This was not saved, and nothing has changed.");
    emit changed();
    return errors;
}

void LogModel::remove(int place)
{
    const DataSet *set = find(m_listed);
    if (!set || place < 0 || size_t(place) >= set->records.size())
        return;
    Project project = *m_project();
    for (DataSet &changed : project.dataSets) {
        if (toQt(changed.id) == m_listed)
            deleteEntry(changed, size_t(place));
    }
    m_saved.reset();
    m_save(project);
    emit changed();
}

void LogModel::clear()
{
    m_saved.reset();
    m_conflict.reset();
    m_error.clear();
    m_newNameError.clear();
    m_newValueError.clear();
    m_listed.clear();
    useNow();
    emit changed();
}
