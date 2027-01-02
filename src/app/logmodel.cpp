// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "logmodel.h"

#include "convert.h"
#include "medication.h"
#include "spans.h"
#include "importfile.h"
#include "text.h"
#include "yesno.h"
#include "yesnotext.h"

#include <QHash>
#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <map>

using namespace basset;

namespace {
constexpr int EntriesAtOnce = 50;
constexpr size_t FewTaps = 4; // of what was started here
constexpr size_t MostTaps = 8; // with the medications that are used most
constexpr size_t FewWords = 8; // that fit on buttons
constexpr int UsualWords = 3; // of more than that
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

QString wayOf(const DataSet &set)
{
    const Reading &reading = set.reading;
    if (const auto detail = detailOf(set)) {
        return *detail == Detail::YesNo ? QStringLiteral("yesno")
            : *detail == Detail::Levels ? QStringLiteral("levels") : QStringLiteral("scale");
    }
    if (reading.kind == Kind::Number && reading.entry == Entry::Count)
        return QStringLiteral("count");
    if (holdsSpans(set))
        return QStringLiteral("span");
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
    const QString way = wayOf(set);
    if (way == QStringLiteral("levels")) {
        for (int level = -3; level <= 3; ++level)
            options.append(toQt(moodLevelName(level)));
    } else if (way == QStringLiteral("scale")) {
        for (double step = set.reading.low; step <= set.reading.high; ++step)
            options.append(QString::number(step));
    } else if (way == QStringLiteral("words")) {
        std::vector<std::string> words;
        dailyWords(set.records, words);
        for (const std::string &word : words)
            options.append(toQt(word));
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

// Puts what is used most first and the others by name, if there are too many for buttons.
// Returns how many come first.
int sortByUse(QStringList &options, const DataSet &set)
{
    if (size_t(options.size()) <= FewWords || wayOf(set) != QStringLiteral("words"))
        return 0;
    QHash<QString, int> used;
    for (const Record &record : set.records)
        ++used[toQt(record.text).simplified().toLower()];
    const auto count = [&](const QString &option) { return used.value(option.simplified().toLower()); };
    std::stable_sort(options.begin(), options.end(),
                     [&](const QString &a, const QString &b) { return count(a) > count(b); });
    std::sort(options.begin() + UsualWords, options.end(),
              [](const QString &a, const QString &b) { return QString::localeAwareCompare(a, b) < 0; });
    return UsualWords;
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
    const auto now = detailOf(set);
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

LogModel::LogModel(std::function<const Project *()> project, std::function<bool(const Project &)> save,
                   std::function<const Library &()> library, std::function<bool(const Library &)> saveLibrary,
                   std::function<bool(const QString &)> isInMyData, std::function<void(const QString &)> eraseUnused, QObject *parent)
    : QObject(parent)
    , m_project(std::move(project))
    , m_save(std::move(save))
    , m_library(std::move(library))
    , m_saveLibrary(std::move(saveLibrary))
    , m_isInMyData(std::move(isInMyData))
    , m_eraseUnused(std::move(eraseUnused))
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

QString LogModel::dayText(Day day)
{
    return dateText(day);
}

std::optional<Day> LogModel::readDay(const QString &date, Day today, QString &error)
{
    error.clear();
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
    if (!day)
        error = tr("Type a date, such as %1.").arg(dateText(today));
    else if (today < *day)
        error = tr("This day has not come yet. Type today's date or an earlier one.");
    return error.isEmpty() ? day : std::nullopt;
}

std::optional<When> LogModel::readWhen(const QString &date, const QString &time, QString &dateError, QString &timeError) const
{
    timeError.clear();
    const QLocale locale;
    const When present = now();
    const auto day = readDay(date, present.day, dateError);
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

QString LogModel::fullDate(const When &when)
{
    const QString day = QLocale().toString(toQt(when.day), QStringLiteral("MMM d, yyyy"));
    return when.isWholeDay() ? day : tr("%1 at %2").arg(day, timeText(when));
}

QString LogModel::clockTime(const When &when)
{
    return timeText(when);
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
    if (reading.kind == Kind::YesNo) {
        if (const auto answer = readYesNo(text))
            return *answer ? YesNoText::yesAnswer(reading) : YesNoText::noAnswer(reading);
    }
    // A health app keeps moods as numbers from -1 to 1, which say little to a person.
    if (const auto mood = reading.isAboutMood() && reading.low == -1 && reading.high == 1 ? reading.number(text)
                                                                                         : std::nullopt)
        return toQt(moodLevelName(moodLevel(*mood)));
    return reading.kind == Kind::Number && !reading.unit.empty() ? toQt(text) + u' ' + toQt(reading.unit) : toQt(text);
}

std::vector<const DataSet *> LogModel::sets() const
{
    std::vector<const DataSet *> sets;
    const Project *project = m_project();
    if (!project)
        return sets;
    // The main measure first, then what was started here, then what came from files.
    for (const DataSet &set : project->dataSets) {
        if (set.reading.kind != Kind::LeaveOut)
            sets.push_back(&set);
    }
    const auto rank = [main = project->mainMeasure()](const DataSet *set) {
        return set == main ? 0 : set->source.empty() ? 1 : 2;
    };
    std::stable_sort(sets.begin(), sets.end(), [&](const DataSet *a, const DataSet *b) { return rank(a) < rank(b); });
    return sets;
}

bool LogModel::isOneTap(const DataSet &set) const
{
    const Library &library = m_library();
    if (library.oneTap)
        return std::find(library.oneTap->begin(), library.oneTap->end(), set.id) != library.oneTap->end();
    // Until the user chooses, the first few that take one tap.
    size_t before = 0;
    for (const DataSet *other : sets()) {
        const QString way = wayOf(*other);
        if (!other->source.empty() || (way != QStringLiteral("yesno") && way != QStringLiteral("count")))
            continue;
        if (other == &set)
            return before < FewTaps;
        ++before;
    }
    const auto isInUse = [](const DataSet &one) {
        return one.reading.kind == Kind::Medication && !one.reading.medication.plan.archived && !one.records.empty();
    };
    if (!isInUse(set))
        return false;
    size_t moreUsed = 0;
    bool isBefore = true;
    for (const DataSet *other : sets()) {
        if (other == &set)
            isBefore = false;
        else if (isInUse(*other))
            moreUsed += other->records.size() > set.records.size() || (isBefore && other->records.size() == set.records.size());
    }
    return std::min(before, FewTaps) + moreUsed < MostTaps;
}

QString LogModel::whenText() const
{
    if (!m_dateError.isEmpty() || !m_timeError.isEmpty())
        return tr("Check the date");
    const When when = m_when.value_or(now());
    const QString day = QLocale().toString(toQt(when.day), when.day.year() == now().day.year() ? QStringLiteral("MMM d")
                                                                                            : QStringLiteral("MMM d, yyyy"));
    const QString text = when.isWholeDay() ? tr("%1, whole day").arg(day) : tr("%1 at %2").arg(day, timeText(when));
    return isNow() ? tr("Now, %1").arg(text) : text;
}

void LogModel::setOneTap(const QString &key, bool oneTap)
{
    const DataSet *set = find(key);
    if (!set || isOneTap(*set) == oneTap)
        return;
    Library library = m_library();
    if (!library.oneTap) {
        library.oneTap.emplace();
        for (const DataSet *other : sets()) {
            if (isOneTap(*other))
                library.oneTap->push_back(other->id);
        }
    }
    auto &ids = *library.oneTap;
    if (oneTap)
        ids.push_back(set->id);
    else
        ids.erase(std::remove(ids.begin(), ids.end(), set->id), ids.end());
    m_saveLibrary(library);
    emit changed();
}

QVariantList LogModel::sources() const
{
    QVariantList list;
    std::map<std::string, std::vector<const DataSet *>> found;
    std::vector<std::string> order;
    for (const DataSet *set : sets()) {
        if (set->source.empty())
            continue;
        if (!found.count(set->source))
            order.push_back(set->source);
        found[set->source].push_back(set);
    }
    const auto &quiet = m_library().quietSources;
    for (const std::string &source : order) {
        QStringList names;
        std::optional<When> newest;
        for (const DataSet *set : found[source]) {
            names.append(toQt(set->reading.name));
            const auto last = std::find_if(set->records.rbegin(), set->records.rend(),
                                           [](const Record &record) { return !record.here; });
            if (last != set->records.rend() && (!newest || *newest < last->when))
                newest = last->when;
        }
        list.append(QVariantMap{{QStringLiteral("name"), toQt(source)},
                                {QStringLiteral("count"), names.size() == 1 ? names.front() : tr("%1 things").arg(names.size())},
                                {QStringLiteral("newest"), newest ? shown(When{newest->day}) : QString()},
                                {QStringLiteral("isHealth"), source == "Apple Health"},
                                {QStringLiteral("savable"), m_healthSaver && m_healthSaver->available()
                                     && std::any_of(found[source].begin(), found[source].end(),
                                                    [](const DataSet *set) { return HealthSaver::isForHealth(*set); })},
                                {QStringLiteral("reminds"), std::find(quiet.begin(), quiet.end(), source) == quiet.end()}});
    }
    return list;
}

void LogModel::setReminds(const QString &source, bool reminds)
{
    Library library = m_library();
    auto &quiet = library.quietSources;
    quiet.erase(std::remove(quiet.begin(), quiet.end(), source.toStdString()), quiet.end());
    if (!reminds)
        quiet.push_back(source.toStdString());
    m_saveLibrary(library);
    emit changed();
}

void LogModel::setShowing(const QString &showing)
{
    m_showing = showing;
    m_fromEntries = false;
    m_error.clear();
    m_newNameError.clear();
    m_newValueError.clear();
    m_spanErrors.clear();
    emit showingChanged();
    emit changed();
}

QVariantMap LogModel::saved() const
{
    if (!m_saved)
        return {};
    const DataSet *set = find(m_saved->key);
    return {{QStringLiteral("text"), set ? tr("%1. %2").arg(toQt(set->reading.name), m_saved->text) : m_saved->text},
            {QStringLiteral("canUndo"), m_saved->canUndo}};
}

QVariantList LogModel::things() const
{
    QVariantList list;
    const auto &quiet = m_library().quietSources;
    const Day today = now().day;
    const auto all = sets();
    const auto lead = std::find_if(all.begin(), all.end(), [](const DataSet *set) {
        return set->reading.isAboutMood() && !holdsSpans(*set);
    });
    for (const DataSet *set : all) {
        const QString key = toQt(set->id);
        const Reading &reading = set->reading;
        QString last;
        if (!set->records.empty()) {
            const Record &record = set->records.back();
            last = holdsSpans(*set) ? tr("Last: %1").arg(shownSpan(record))
                                    : tr("Last: %1, %2").arg(shown(reading, shortened(simplified(record.text), 60)), shown(record.when));
        }
        double counted = 0; // a skipped dose is none
        for (const Record &record : set->records) {
            if (reading.entry == Entry::Count && record.when.day == today)
                counted += reading.value(record.text).value_or(0);
        }
        const auto open = std::find_if(set->records.begin(), set->records.end(),
                                       [](const Record &record) { return record.text == StillGoing; });
        QStringList options = optionsOf(*set);
        const int usual = sortByUse(options, *set);
        QString lastDay;
        qlonglong at = -1;
        if (!set->records.empty()) {
            const When &when = set->records.back().when;
            const int ago = today.number() - when.day.number();
            lastDay = ago == 0 ? tr("today") : ago == 1 ? tr("yesterday")
                : QLocale().toString(toQt(when.day), ago > 1 && ago < 7 ? QStringLiteral("dddd")
                                     : ago >= 0 && ago < 300 ? QStringLiteral("MMM d") : QStringLiteral("MMM yyyy"));
            at = when.day.number() * 86400000ll + (when.isWholeDay() ? 0 : when.milliseconds);
        }
        const bool isSaved = m_saved && m_saved->key == key;
        const bool savable = m_healthSaver && m_healthSaver->available() && HealthSaver::isForHealth(*set);
        const bool saves = savable && m_healthSaver->on();
        list.append(QVariantMap{
            {QStringLiteral("key"), key}, {QStringLiteral("name"), toQt(reading.name)},
            {QStringLiteral("way"), wayOf(*set)}, {QStringLiteral("yes"), YesNoText::yesAnswer(reading)},
            {QStringLiteral("no"), YesNoText::noAnswer(reading)}, {QStringLiteral("options"), options},
            {QStringLiteral("usual"), usual}, {QStringLiteral("leads"), lead != all.end() && *lead == set},
            {QStringLiteral("isMedication"), reading.kind == Kind::Medication},
            {QStringLiteral("archived"), reading.kind == Kind::Medication && reading.medication.plan.archived},
            {QStringLiteral("day"), lastDay}, {QStringLiteral("at"), at},
            {QStringLiteral("unit"), toQt(reading.unit)}, {QStringLiteral("last"), last},
            {QStringLiteral("error"), m_errorKey == key ? m_error : QString()},
            {QStringLiteral("saved"), isSaved ? m_saved->text : QString()},
            {QStringLiteral("canUndo"), isSaved && m_saved->canUndo}, {QStringLiteral("ways"), waysOf(*set)},
            {QStringLiteral("source"), toQt(set->source)},
            {QStringLiteral("savable"), savable}, {QStringLiteral("saves"), saves},
            {QStringLiteral("warns"), !set->source.empty() && !saves && std::find(quiet.begin(), quiet.end(), set->source) == quiet.end()},
            {QStringLiteral("oneTap"), isOneTap(*set)},
            {QStringLiteral("openSince"), holdsSpans(*set) && open != set->records.end() ? fullDate({open->when.day}) : QString()},
            {QStringLiteral("today"), counted == 0 ? tr("Not yet today") : counted == 1 ? tr("Once today")
                                                                                       : tr("%1 times today").arg(counted)}});
    }
    return list;
}

std::optional<std::string> LogModel::textFor(const DataSet &set, const QString &value, QString &error)
{
    const Reading &reading = set.reading;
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
    if (reading.canBeCharted()) {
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
        if (readYesNoWord(typed.toStdString()) && detailOf(set))
            return typed.toStdString(); // from when it was a yes or no
    }
    if (const std::string text = typed.toStdString(); reading.kind != Kind::Number && reading.value(text))
        return text;
    error = reading.kind == Kind::YesNo || detailOf(set) == Detail::YesNo ? tr("Choose one of the two.")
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
    const auto text = textFor(*set, value, m_error);
    if (text && (!m_dateError.isEmpty() || !m_timeError.isEmpty()))
        m_error = tr("Correct the date or time at the top first.");
    if (!text || !m_error.isEmpty()) {
        emit changed();
        return false;
    }
    const Record record{m_when.value_or(now()), *text, !set->source.empty()};
    // One more is always one more, also in the same minute.
    if (set->reading.kind != Kind::Note && set->reading.entry != Entry::Count) {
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
    const bool wasNew = m_saved->isNew && it->records.empty() && it->replaced.empty();
    if (wasNew) {
        if (project.mainSet == it->id)
            project.mainSet.clear();
        project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), ChartItem(it->id)), project.layers.end());
        project.dataSets.erase(it);
    }
    if (m_save(project)) {
        if (wasNew)
            m_eraseUnused(m_saved->key);
        m_saved.reset();
    }
    emit changed();
}

QStringList LogModel::answersFor(const QString &name)
{
    Reading reading;
    reading.kind = isMoodName(name) ? Kind::Mood : Kind::YesNo;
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
    m_newNameError = nameError(wanted);

    DataSet set;
    set.id = newId();
    set.reading.name = wanted.toStdString();
    const bool isMood = isMoodName(wanted);
    if (way == QStringLiteral("yesno") || way == QStringLiteral("scale")) {
        set.reading.kind = isMood ? Kind::Mood : Kind::YesNo;
        set.reading.asYesNo = isMood;
        set.reading.entry = isMood ? Entry::YesNo : Entry::Plain;
        set.reading.combine = Combine::Last; // a later answer on the same day corrects the first
        if (way == QStringLiteral("scale")) {
            changeTo(set, Detail::Scale);
            set.reading.combine = Combine::Average;
        }
    } else if (way == QStringLiteral("note")) {
        set.reading.kind = Kind::Note;
    } else if (way == QStringLiteral("count")) {
        set.reading.entry = Entry::Count;
        set.reading.combine = Combine::Total;
    } else {
        set.reading.unit = unit.simplified().toStdString();
        set.reading.combine = addUp ? Combine::Total : Combine::Average;
    }
    const auto text = textFor(set, value, m_newValueError);
    if (text && (!m_dateError.isEmpty() || !m_timeError.isEmpty()))
        m_newValueError = tr("Correct the date or time at the top first.");
    if (!m_newNameError.isEmpty() || !m_newValueError.isEmpty()) {
        emit changed();
        return false;
    }

    const Record record{m_when.value_or(now()), *text};
    return start(std::move(set), record,
                 tr("Saved: %1, %2.").arg(shown(set.reading, shortened(simplified(record.text), 60)), shown(record.when)));
}

QString LogModel::nameError(const QString &name) const
{
    if (name.isEmpty())
        return tr("Type a name, such as Mood or Coffee.");
    for (const DataSet &set : m_project()->dataSets) {
        if (toQt(set.reading.name).compare(name, Qt::CaseInsensitive) == 0)
            return tr("This project already has something called %1. Type a different name.").arg(toQt(set.reading.name));
    }
    if (m_isInMyData(name))
        return tr("My data already has %1. To use it here, go to Import data, or type a different name.").arg(name);
    return {};
}

bool LogModel::start(DataSet set, const Record &record, const QString &text)
{
    addEntry(set, record);
    Project project = *m_project();
    const bool isMain = !project.mainMeasure() && set.reading.canBeMain();
    if (isMain)
        project.mainSet = set.id; // what was started first stays the main measure
    const Saved saved{toQt(set.id), text, record, {}, {}, true, true};
    const QString way = wayOf(set);
    project.dataSets.push_back(std::move(set));
    // On the chart at once, as long as it also fits on a phone's.
    constexpr size_t FewLayers = 3;
    const ChartItem item = project.dataSets.back().id;
    if (!isMain && project.canShow(item) && project.shownLayers().size() < FewLayers)
        project.layers.push_back(item);
    const bool done = m_save(project);
    if (done) {
        m_saved = saved;
        // Something that takes one tap goes to the top, while there is room.
        const auto taps = sets();
        if ((way == QStringLiteral("yesno") || way == QStringLiteral("count")) && m_library().oneTap
            && size_t(std::count_if(taps.begin(), taps.end(), [this](const DataSet *other) { return isOneTap(*other); })) < FewTaps)
            setOneTap(saved.key, true);
    }
    emit changed();
    emit whenChanged();
    return done;
}

QString LogModel::shownSpan(const Record &record)
{
    const auto last = spanEnd(record, record.when.day);
    const QString first = fullDate({record.when.day});
    return record.text == StillGoing ? tr("%1, still going").arg(first)
        : !last ? toQt(record.text) : *last == record.when.day ? first : tr("%1 to %2").arg(first, fullDate({*last}));
}

bool LogModel::logSpan(const QString &key, const QString &name, const QString &first, const QString &last)
{
    m_newNameError.clear();
    m_spanErrors.clear();
    m_saved.reset();
    const DataSet *set = find(key);
    if (!m_project() || (set && !holdsSpans(*set)))
        return false;
    const auto &records = set ? set->records : std::vector<Record>();
    const auto open = std::find_if(records.begin(), records.end(), [](const Record &record) { return record.text == StillGoing; });
    const QString wanted = name.simplified();
    if (!set)
        m_newNameError = nameError(wanted);
    QString firstError;
    QString lastError;
    QString noTime;
    const auto from = open != records.end() ? std::optional(open->when) : readWhen(first, {}, firstError, noTime);
    const auto to = last.isEmpty() ? std::nullopt : readWhen(last, {}, lastError, noTime);
    if (from && to && to->day < from->day)
        lastError = tr("This is before the first day.");
    if (!firstError.isEmpty())
        m_spanErrors[QStringLiteral("first")] = firstError;
    if (!lastError.isEmpty())
        m_spanErrors[QStringLiteral("last")] = lastError;
    if (!m_newNameError.isEmpty() || !m_spanErrors.isEmpty()) {
        emit changed();
        return false;
    }
    const Record record{{from->day}, spanText(to ? std::optional(to->day) : std::nullopt)};
    const QString text = tr("Saved: %1.").arg(shownSpan(record));
    if (!set) {
        DataSet made;
        made.id = newId();
        made.reading.name = wanted.toStdString();
        made.reading.kind = Kind::YesNo;
        made.reading.entry = Entry::Span;
        made.reading.combine = Combine::Last;
        return start(std::move(made), record, text);
    }
    Project project = *m_project();
    DataSet &changed = *std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                     [&](const DataSet &other) { return other.id == set->id; });
    Saved saved{key, text, record};
    saved.canUndo = true;
    if (open != records.end()) {
        saved.before.push_back(*open);
        correctEntry(changed, size_t(open - records.begin()), record);
    } else if (std::any_of(records.begin(), records.end(), [&](const Record &other) {
                   return other.when == record.when && other.text == record.text;
               })) {
        m_saved = Saved{key, tr("You already logged %1.").arg(shownSpan(record)), record};
        emit this->changed();
        return true;
    } else {
        addEntry(changed, record);
    }
    const bool done = m_save(project);
    if (done)
        m_saved = saved;
    emit this->changed();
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
        if (holdsSpans(*set)) {
            const int days = spanEnd(record, now().day).value_or(record.when.day).number() - record.when.day.number() + 1;
            list.append(QVariantMap{{QStringLiteral("place"), int(place)}, {QStringLiteral("when"), shownSpan(record)},
                                    {QStringLiteral("value"), days == 1 ? tr("1 day") : tr("%1 days").arg(days)},
                                    {QStringLiteral("from"), QString()}});
            continue;
        }
        list.append(QVariantMap{{QStringLiteral("place"), int(place)}, {QStringLiteral("when"), shown(record.when)},
                                {QStringLiteral("value"), shown(set->reading, shortened(simplified(record.text), 80))},
                                {QStringLiteral("from"), set->source.empty() ? QString()
                                     : !record.here ? toQt(set->source)
                                     : record.health ? record.health->saved ? tr("Also in Apple Health") : tr("Not in Apple Health yet")
                                     : readYesNoWord(record.text) && set->reading.canBeCharted() ? tr("Logged here as yes or no")
                                                                                                : tr("Only in this app")}});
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
    if (holdsSpans(*set)) {
        const auto last = spanEnd(record, record.when.day);
        return {{QStringLiteral("way"), QStringLiteral("span")}, {QStringLiteral("date"), dateText(record.when.day)},
                {QStringLiteral("time"), last && record.text != StillGoing ? dateText(*last) : QString()},
                {QStringLiteral("value"), QString()}, {QStringLiteral("shown"), shownSpan(record)}};
    }
    const auto word = set->reading.kind == Kind::YesNo ? readYesNo(record.text) : readYesNoWord(record.text);
    const auto detail = detailOf(*set);
    const bool isAnswer = word && detail;
    // An answer without a level can get one, but only from the user.
    const bool hasLevels = detail == Detail::Levels;
    const bool isLevel = hasLevels && !isAnswer && set->reading.low == -1 && set->reading.high == 1;
    return {{QStringLiteral("date"), dateText(record.when.day)},
            {QStringLiteral("time"), timeText(record.when)},
            {QStringLiteral("way"), hasLevels && (isAnswer || isLevel) ? QStringLiteral("levels")
                                    : isAnswer ? QStringLiteral("yesno") : wayOf(*set)},
            {QStringLiteral("options"), optionsOf(*set)},
            {QStringLiteral("lacksLevel"), hasLevels && isAnswer},
            {QStringLiteral("value"), isAnswer ? *word ? QStringLiteral("yes") : QStringLiteral("no")
                                      : isLevel ? shown(set->reading, record.text) : toQt(record.text)},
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
    auto when = sameWhen ? std::optional(old.when) : std::nullopt;
    if (!sameWhen && holdsSpans(*set)) {
        // The second date is the last day, or empty while it is still going.
        QString noTime;
        when = readWhen(date, {}, dateError, noTime);
        const auto last = time.trimmed().isEmpty() ? std::nullopt : readWhen(time, {}, timeError, noTime);
        if (when && last && last->day < when->day)
            timeError = tr("This is before the first day.");
        return saveCorrected(place, when, spanText(last ? std::optional(last->day) : std::nullopt), dateError, timeError, {});
    }
    if (!sameWhen)
        when = readWhen(date, time, dateError, timeError);
    const auto text = sameValue ? std::optional(old.text) : textFor(*set, value, valueError);
    if (when && !sameWhen && set->reading.kind != Kind::Note && !canAddUp(set->reading)) {
        const auto there = entriesAt(*set, *when);
        if (std::any_of(there.begin(), there.end(), [&](size_t other) { return other != size_t(place); }))
            timeError = tr("There is another entry at that time. Correct or delete that one instead.");
    }
    return saveCorrected(place, when, text, dateError, timeError, valueError);
}

QVariantMap LogModel::saveCorrected(int place, const std::optional<When> &when, const std::optional<std::string> &text,
                                    const QString &dateError, const QString &timeError, const QString &valueError)
{
    const DataSet *set = find(m_listed);
    const Record old = set->records[size_t(place)];
    const bool isSourced = !set->source.empty();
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
            correctEntry(changed, size_t(place), {*when, *text, old.here || isSourced});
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
    setShowing({});
    emit changed();
}
