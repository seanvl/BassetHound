// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "convert.h"
#include "link.h"
#include "text.h"
#include "words.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QTimeZone>
#include <QUuid>

#include <algorithm>
#include <cmath>

using namespace basset;

static AppModel *theApp = nullptr;

static constexpr qint64 SizeLimit = 100 * 1024 * 1024;

static std::string newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
}

static std::string now()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
}

static ImportDraft readDraft(const QByteArray &bytes, FileError &error)
{
    // Looking up the zone is slow on some systems, so it happens once.
    const QTimeZone zone = QTimeZone::systemTimeZone();
    return ImportDraft::read({bytes.constData(), size_t(bytes.size())}, error, [zone](std::int64_t utc) {
        return zone.offsetFromUtc(QDateTime::fromSecsSinceEpoch(utc)) / 60;
    });
}

// Gives new data sets what the engine leaves to the app.
static std::vector<DataSet> finished(const ImportDraft &draft, const QString &fileName)
{
    std::vector<DataSet> sets = draft.dataSets();
    for (DataSet &set : sets) {
        set.id = newId();
        set.source = fileName.toStdString();
    }
    return sets;
}

AppModel::AppModel(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_store(folder)
    , m_list(m_store, m_projects)
{
    theApp = this;
    int unreadable = 0;
    m_projects = m_store.loadAll(&unreadable);
    if (unreadable)
        m_notice = tr("%n project file(s) could not be opened, and were left as they are. A newer "
                      "version of the app may have made them. They are in %1.", nullptr, unreadable)
                       .arg(QDir::toNativeSeparators(folder));
    const QString problem = m_list.load();
    if (!problem.isEmpty())
        m_notice += (m_notice.isEmpty() ? QString() : QStringLiteral("\n")) + problem;
    connect(this, &AppModel::projectsChanged, &m_list, &ProjectList::refresh);
    connect(&m_columns, &ColumnsModel::edited, this, [this] {
        m_tidyError.clear();
        emit tidyChanged();
    });
}

AppModel::~AppModel()
{
    theApp = nullptr;
}

AppModel *AppModel::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(theApp);
    QJSEngine::setObjectOwnership(theApp, QJSEngine::CppOwnership);
    return theApp;
}

int AppModel::windowFlags()
{
    // Phones draw behind the status bar and the rounded corners. Without this,
    // Qt 6.9 and newer leave black bars there. Main.qml keeps the text clear.
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0) && (defined(Q_OS_IOS) || defined(Q_OS_ANDROID))
    return int(Qt::Window | Qt::ExpandedClientAreaHint);
#else
    return int(Qt::Window);
#endif
}

Project *AppModel::current()
{
    const auto it = std::find_if(m_projects.begin(), m_projects.end(),
                                 [this](const Project &project) { return toQt(project.id) == m_current; });
    return it == m_projects.end() ? nullptr : &*it;
}

const Project *AppModel::current() const
{
    return const_cast<AppModel *>(this)->current();
}

void AppModel::setPage(const QString &page)
{
    if (page == m_page)
        return;
    m_page = page;
    emit pageChanged();
}

void AppModel::setNotice(const QString &notice)
{
    m_notice = notice;
    emit noticeChanged();
}

void AppModel::setTidyError(const QString &error)
{
    m_tidyError = error;
    emit tidyChanged();
}

QVariantList AppModel::projects() const
{
    QVariantList list;
    for (const Project &project : m_projects) {
        QStringList names;
        for (const DataSet &set : project.dataSets)
            names.append(toQt(set.reading.name));
        list.append(QVariantMap{{QStringLiteral("id"), toQt(project.id)},
                                {QStringLiteral("name"), toQt(project.name)},
                                {QStringLiteral("holds"), names.join(QStringLiteral(", "))}});
    }
    return list;
}

QString AppModel::projectName() const
{
    const Project *project = current();
    return project ? toQt(project->name) : QString();
}

bool AppModel::hasData() const
{
    const Project *project = current();
    return project && !project->dataSets.empty();
}

const DataSet *AppModel::mainMeasure() const
{
    const Project *project = current();
    return project ? project->mainMeasure() : nullptr;
}

QString AppModel::measureName() const
{
    const DataSet *set = mainMeasure();
    return set ? toQt(set->reading.name) : QString();
}

Series AppModel::measureSeries(int days) const
{
    const DataSet *set = mainMeasure();
    const Series all = set ? Series::from(daily(set->records, set->reading)) : Series();
    return days > 0 ? all.last(size_t(days)) : all;
}

bool AppModel::showsDaylight() const
{
    return daylightPlace() != nullptr;
}

QString AppModel::cityName() const
{
    const Project *project = current();
    return project && project->city ? toQt(project->city->name) : QString();
}

const Place *AppModel::daylightPlace() const
{
    const Project *project = current();
    return project && project->showsDaylight && project->city ? &project->city->place : nullptr;
}

QVariantList AppModel::findCities(const QString &typed)
{
    constexpr size_t MostShown = 6;
    if (!m_cities) {
        QFile file(QStringLiteral(":/data/cities.txt"));
        const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        m_cities = std::make_unique<Cities>(std::string_view(bytes.constData(), size_t(bytes.size())));
    }
    m_foundCities = m_cities->find(typed.toStdString(), MostShown);
    QVariantList list;
    const QLocale locale;
    for (const City &city : m_foundCities) {
        // Tells apart two places with the same name.
        const double latitude = city.place.latitude;
        const double longitude = city.place.longitude;
        list.append(QVariantMap{
            {QStringLiteral("name"), toQt(city.name)},
            {QStringLiteral("where"),
             (latitude < 0 ? tr("%1\u00b0 south") : tr("%1\u00b0 north")).arg(locale.toString(std::abs(latitude), 'f', 1))
                 + QStringLiteral(", ")
                 + (longitude < 0 ? tr("%1\u00b0 west") : tr("%1\u00b0 east"))
                       .arg(locale.toString(std::abs(longitude), 'f', 1))}});
    }
    return list;
}

void AppModel::chooseCity(int index)
{
    if (!current() || index < 0 || size_t(index) >= m_foundCities.size())
        return;
    Project project = *current();
    project.city = m_foundCities[size_t(index)];
    project.showsDaylight = true;
    keep(project);
}

void AppModel::setShowsDaylight(bool shows)
{
    if (!current())
        return;
    Project project = *current();
    project.showsDaylight = shows && project.city;
    keep(project);
}

QVariantMap AppModel::daylightAnswer(int days) const
{
    const DataSet *set = mainMeasure();
    const Place *place = daylightPlace();
    const Series series = measureSeries(days);
    if (!set || !place || series.values.empty())
        return {};

    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const Matched matched =
        match(daily(set->records, set->reading), daylightHours(from, to, *place), from, to);
    const Answer result = answer(matched.pairs, pearson(matched.pairs));
    const AnswerWords words = inWords(result, set->reading, daylightWords());

    const bool isMood = set->reading.kind == Kind::Mood;
    const QLocale locale;
    const QString name = toQt(set->reading.name);

    const auto inDays = [](int count) {
        return count == 1 ? tr("1 day") : tr("%1 days").arg(count);
    };

    // How the measure was on the shortest, middle and longest days.
    QVariantList groups;
    if (result.moreNeeded == 0 && result.correlation) {
        const auto thirdsOfDays = thirds(matched.pairs);
        const QString names[] = {tr("Shortest days"), tr("In between"), tr("Longest days")};
        double largest = isMood ? 1 : 0;
        for (const Group &group : thirdsOfDays)
            largest = std::max(largest, std::abs(group.average));
        for (size_t i = thirdsOfDays.size(); i-- > 0;) {
            const Group &group = thirdsOfDays[i];
            if (group.days == 0)
                continue;
            const QString number = locale.toString(group.average, 'g', 3);
            const QString unit = toQt(set->reading.unit);
            groups.append(QVariantMap{
                {QStringLiteral("name"), names[i]},
                {QStringLiteral("days"), inDays(group.days)},
                {QStringLiteral("value"), isMood ? toQt(moodLevelName(moodLevel(group.average)))
                                                 : unit.isEmpty() ? number : number + u' ' + unit},
                {QStringLiteral("share"), largest > 0 ? group.average / largest : 0.0}});
        }
    }

    static const QString combined[] = {tr("their average"), tr("their total"), tr("the first one"),
                                       tr("the last one"), tr("the highest"), tr("the lowest")};
    const auto date = [&locale](Day day) {
        return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy"));
    };
    QStringList how;
    if (result.correlation)
        how.append(tr("Correlation (Pearson, day by day): %1, where 0 is no link and 1 or \u22121 is a "
                      "perfect one.").arg(locale.toString(*result.correlation, 'f', 2).replace(u'-', QChar(0x2212))));
    how.append(tr("Based on %1 from %2 to %3.").arg(inDays(result.days), date(from), date(to)));
    if (matched.leftOut) {
        how.append(tr("Left out: %1 with no record. Days you skipped may have been different from the "
                      "ones you recorded.").arg(inDays(matched.leftOut)));
    }
    how.append(tr("When %1 was recorded several times in a day, the app used %2.")
                   .arg(name, combined[int(set->reading.combine)]));
    if (isMood)
        how.append(tr("The exact values were compared, not the seven names."));
    how.append(tr("Daylight is from sunrise to sunset in %1, worked out on this device.").arg(cityName()));

    return {{QStringLiteral("verdict"), toQt(words.verdict)},
            {QStringLiteral("sentence"), toQt(words.sentence)},
            {QStringLiteral("more"), toQt(words.more)},
            {QStringLiteral("groupsTitle"), tr("%1 by length of day").arg(name)},
            {QStringLiteral("groups"), groups},
            {QStringLiteral("fromMiddle"), isMood},
            {QStringLiteral("how"), how.join(u' ')}};
}

void AppModel::reportNotSaved(const QString &error)
{
    if (error.isEmpty())
        return;
    m_problem = {{QStringLiteral("title"), tr("This was not saved")}, {QStringLiteral("text"), error}};
    emit problemChanged();
}

bool AppModel::keep(const Project &project)
{
    const QString error = m_store.save(project);
    if (!error.isEmpty()) {
        reportNotSaved(error);
        return false;
    }
    if (Project *old = current())
        *old = project;
    else
        m_projects.append(project);
    m_current = toQt(project.id);
    emit projectsChanged();
    emit projectChanged();
    emit measureChanged();
    return true;
}

QString AppModel::nameProblem(const QString &wanted, const QString &self) const
{
    if (wanted.isEmpty())
        return tr("Type a name for the project, such as My mood.");
    for (const Project &project : m_projects) {
        if (toQt(project.id) != self && toQt(project.name).compare(wanted, Qt::CaseInsensitive) == 0)
            return tr("You already have a project called %1. Type a different name.")
                .arg(toQt(project.name));
    }
    return {};
}

QString AppModel::createProject(const QString &name, const QString &folder,
                                const QString &description)
{
    const QString wanted = name.simplified();
    const QString problem = nameProblem(wanted, {});
    if (!problem.isEmpty())
        return problem;
    m_current.clear();
    if (keep({newId(), wanted.toStdString(), {}, now(), {}, {}, false,
              description.trimmed().toStdString()})) {
        reportNotSaved(m_list.place(m_current, folder));
        m_list.opened(m_current);
        setPage(QStringLiteral("import"));
    }
    return {};
}

QString AppModel::editProject(const QString &id, const QString &name, const QString &description)
{
    const QString wanted = name.simplified();
    const QString problem = nameProblem(wanted, id);
    if (!problem.isEmpty())
        return problem;
    for (Project &project : m_projects) {
        if (toQt(project.id) != id)
            continue;
        Project edited = project;
        edited.name = wanted.toStdString();
        edited.description = description.trimmed().toStdString();
        const QString error = m_store.save(edited);
        if (!error.isEmpty())
            return error;
        project = std::move(edited);
    }
    emit projectsChanged();
    emit projectChanged();
    return {};
}

void AppModel::openProject(const QString &id)
{
    m_current = id;
    m_list.opened(id);
    emit projectChanged();
    emit measureChanged();
    setPage(hasData() ? QStringLiteral("chart") : QStringLiteral("import"));
}

void AppModel::deleteProject(const QString &id)
{
    setNotice(m_store.remove(id));
    if (!m_notice.isEmpty())
        return;
    if (m_current == id)
        m_current.clear();
    m_projects.removeIf([&](const Project &project) { return toQt(project.id) == id; });
    m_list.forget(id);
    emit projectsChanged();
    emit projectChanged();
}

void AppModel::setFavorite(const QString &id, bool favorite)
{
    reportNotSaved(m_list.setFavorite(id, favorite));
}

void AppModel::deleteFolder(const QString &id)
{
    reportNotSaved(m_list.deleteFolder(id));
}

void AppModel::openSample()
{
    const QString name = tr("Made-up example");
    const Project *old = nullptr; // the example, if everything in it was deleted
    for (const Project &project : m_projects) {
        if (toQt(project.name) != name)
            continue;
        if (!project.dataSets.empty())
            return openProject(toQt(project.id));
        old = &project;
    }
    FileError error;
    QFile file(QStringLiteral(":/samples/mood-and-sleep.csv"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto draft = readDraft(file.readAll(), error);
    Project project{newId(), name.toStdString(), {}, now(),
                    finished(draft, QFileInfo(file).fileName()),
                    City{"Oslo, Norway", {59.91, 10.75}}, false}; // as in tools/make_samples.py
    if (const DataSet *main = project.mainMeasure())
        project.mainSet = main->id;
    if (old) { // its data comes back, and what was said about it stays
        project.id = old->id;
        project.description = old->description;
        project.savedLayers = old->savedLayers;
        project.others = old->others;
    }
    m_current = old ? toQt(old->id) : QString();
    if (keep(project)) {
        m_list.opened(m_current);
        setPage(QStringLiteral("chart"));
    }
}

void AppModel::showProjects()
{
    m_draft.reset();
    setNotice({});
    setPage(QStringLiteral("projects"));
}

void AppModel::showImport()
{
    setPage(QStringLiteral("import"));
}

void AppModel::showChart()
{
    if (hasData())
        setPage(QStringLiteral("chart"));
}

void AppModel::reject(const QString &fileName, const QString &title, const QString &fix)
{
    m_store.logRejected(fileName, {title});
    m_problem = {{QStringLiteral("title"), tr("%1 was not imported").arg(fileName)},
                 {QStringLiteral("first"), title},
                 {QStringLiteral("text"), fix}};
    emit problemChanged();
}

void AppModel::reject(const ImportDraft &draft, const std::vector<Problem> &problems)
{
    constexpr int MostShown = 50;
    QStringList reasons;
    QVariantList others;
    bool values = true;
    const auto shorten = [](const std::string &text) { return toQt(shortened(text, 160)); };
    for (const Problem &problem : problems) {
        reasons.append(toQt(problem.title));
        values = values && problem.aboutValue;
        if (reasons.size() > 1 && others.size() < MostShown)
            others.append(QVariantMap{{QStringLiteral("title"), toQt(problem.title)},
                                      {QStringLiteral("original"), shorten(problem.original)}});
    }
    m_store.logRejected(m_fileName, reasons);

    const Problem &first = problems.front();
    const QLocale locale;
    const qsizetype more = qsizetype(problems.size()) - 1;
    m_problem = {
        {QStringLiteral("title"), tr("%1 was not imported").arg(m_fileName)},
        {QStringLiteral("count"),
         more == 0 ? tr("One of its %1 records has a problem. Nothing from the file was saved.")
                         .arg(locale.toString(qulonglong(draft.rowCount())))
                   : tr("The app found %1 problems in its %2 records. Nothing from the file was saved.")
                         .arg(locale.toString(qulonglong(problems.size())), locale.toString(qulonglong(draft.rowCount())))},
        {QStringLiteral("first"), toQt(first.title)},
        {QStringLiteral("original"), shorten(first.original)},
        {QStringLiteral("text"), toQt(first.fix) + u' ' + tr("Then import the file again.")},
        {QStringLiteral("others"), others},
        {QStringLiteral("othersTitle"),
         more > MostShown ? tr("See the next %1 of %2 other problems").arg(MostShown).arg(more)
                          : more == 1 ? tr("See the other problem") : tr("See the other %1 problems").arg(more)},
        {QStringLiteral("canAdjust"), values},
    };
    emit problemChanged();
}

void AppModel::importFile(const QUrl &url)
{
    // On a phone, the address can be something only QFile understands.
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    const QString name = QFileInfo(url.path()).fileName();
    m_draft.reset();
    if (!current())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return reject(name, tr("The app could not open this file (%1)").arg(file.errorString()),
                      tr("Check that the file is still there and that you are allowed to open it, "
                         "then choose it again."));
    }
    if (file.size() > SizeLimit) {
        return reject(name, tr("This file is larger than 100 MB"),
                      tr("Split it into smaller files, and import them one at a time."));
    }

    FileError error;
    auto draft = std::make_unique<ImportDraft>(readDraft(file.readAll(), error));
    if (!error.title.empty())
        return reject(name, toQt(error.title), toQt(error.fix));
    m_fileName = name;
    m_draft = std::move(draft);
    findMatches();
    // What the user chose for the same data before is a better guess than a new one.
    for (size_t i = 0; i < m_matches.size(); ++i) {
        if (!m_matches[i] || !m_matches[i]->overlap.fits)
            continue;
        Reading reading = current()->dataSets[m_matches[i]->set].reading;
        if (reading.kind == Kind::LeaveOut)
            continue;
        reading.name = m_draft->readings[i].name;
        m_draft->readings[i] = reading;
    }
    auto problems = m_draft->check();
    // Problems with the dates can wait until it is clear which column holds them.
    if (!m_draft->dateColumnIsKnown()) {
        problems.erase(std::remove_if(problems.begin(), problems.end(),
                                      [](const Problem &problem) { return problem.aboutValue; }),
                       problems.end());
    }
    if (problems.empty()) {
        showDraft();
        return setPage(QStringLiteral("tidy"));
    }
    reject(*m_draft, problems);
}

QStringList AppModel::takenNames() const
{
    QStringList names;
    const Project *project = current();
    if (project && m_draft) {
        for (const DataSet &set : project->dataSets)
            names.append(toQt(set.reading.name));
    }
    return names;
}

void AppModel::findMatches()
{
    m_matches.clear();
    // Until the dates are clear, there is nothing to compare.
    if (current() && m_draft->dateColumnIsKnown() && m_draft->dateOrder())
        m_matches = basset::findMatches(*m_draft, current()->dataSets);
}

void AppModel::putMatches(QList<ColumnsModel::Column> &columns) const
{
    const QLocale locale;
    const auto number = [&locale](int count) { return locale.toString(count); };
    const auto option = [](Join join, const QString &text) {
        return QVariantMap{{QStringLiteral("join"), int(join)}, {QStringLiteral("text"), text}};
    };
    for (int i = 0; i < columns.size(); ++i) {
        ColumnsModel::Column &column = columns[i];
        column.match.clear();
        column.join = Join::Separate;
        if (size_t(i) >= m_matches.size() || !m_matches[size_t(i)])
            continue;
        const Match &match = *m_matches[size_t(i)];
        const Overlap &overlap = match.overlap;
        const QString name = toQt(current()->dataSets[match.set].reading.name);
        QString title;
        QStringList text;
        QVariantList options;
        if (overlap.nothingNew()) {
            title = tr("Already in this project");
            text.append(overlap.same == 0 ? tr("This column is blank, and so is %1.").arg(name)
                        : overlap.same == 1 ? tr("Its one record is in %1.").arg(name)
                                            : tr("All %1 records are in %2.").arg(number(overlap.same), name));
            options = {option(Join::KeepOld, tr("Don't add it again")),
                       option(Join::Separate, tr("Add a second copy"))};
        } else if (!overlap.fits) {
            title = tr("Not added to %1").arg(name);
            text.append(tr("Some of these values don't fit how %1 is read, so this becomes a data set of "
                           "its own.").arg(name));
        } else {
            title = overlap.changed ? tr("Some values differ from %1").arg(name)
                                    : tr("Is this more of %1?").arg(name);
            if (overlap.changed) {
                QString when = locale.toString(toQt(overlap.when.day), QStringLiteral("MMM d, yyyy"));
                if (!overlap.when.isWholeDay())
                    when = tr("%1 at %2").arg(when, locale.toString(QTime::fromMSecsSinceStartOfDay(overlap.when.milliseconds),
                                                                    QLocale::ShortFormat));
                const auto value = [](const std::string &from) { return toQt(shortened(simplified(from), 60)); };
                text.append(tr("On %1, the project has %2 and this file has %3.")
                                .arg(when, value(overlap.oldText), value(overlap.newText)));
                text.append(overlap.changed == 1 ? tr("That is the only difference.")
                                                 : tr("%1 records differ like this.").arg(number(overlap.changed)));
            }
            if (overlap.added) {
                text.append(overlap.added == 1 ? tr("The file has 1 new record.")
                                               : tr("The file has %1 new records.").arg(number(overlap.added)));
            }
            if (overlap.same && !overlap.changed)
                text.append(tr("The rest is already there."));
            if (overlap.changed) {
                options = {option(Join::KeepOld, tr("Keep the project's values")),
                           option(Join::UseNew, tr("Use the file's values"))};
                if (overlap.added)
                    text.append(tr("They are added too, unless you keep it separate."));
            } else {
                options = {option(Join::KeepOld, tr("Add what is new to %1").arg(name))};
            }
            options.append(option(Join::Separate, tr("Keep it separate")));
        }
        column.join = match.join;
        column.match = {{QStringLiteral("name"), name},
                        {QStringLiteral("title"), title},
                        {QStringLiteral("text"), text.join(u' ')},
                        {QStringLiteral("options"), options},
                        {QStringLiteral("nothingNew"), overlap.nothingNew()}};
    }
}

void AppModel::showDraft()
{
    // A name the project already has gets a number, so the guess can be saved.
    QStringList used = takenNames();
    QList<ColumnsModel::Column> columns;
    for (size_t i = 0; i < m_draft->readings.size(); ++i) {
        ColumnsModel::Column column{toQt(newId()), m_draft->readings[i], m_draft->facts[i], {}, {},
                                    isData(i)};
        // Hidden ones too, as they show up when the user picks another date column.
        const QString wanted = toQt(column.reading.name);
        QString name = wanted;
        for (int n = 2; used.contains(name, Qt::CaseInsensitive); ++n)
            name = wanted + u' ' + QString::number(n);
        column.reading.name = name.toStdString();
        used.append(name);
        columns.append(column);
    }
    putMatches(columns);
    m_mainKey.clear();
    m_columns.setColumns(columns);
}

void AppModel::editData()
{
    const Project *project = current();
    if (!project)
        return;
    m_draft.reset();
    QList<ColumnsModel::Column> columns;
    for (const DataSet &set : project->dataSets) {
        std::vector<std::string_view> values;
        values.reserve(set.records.size());
        for (const Record &record : set.records)
            values.push_back(record.text);
        columns.append({toQt(set.id), set.reading, lookAt(values, set.reading), {}, {}, true});
    }
    m_mainKey = toQt(project->mainSet);
    m_columns.setColumns(columns);
    setPage(QStringLiteral("tidy"));
}

void AppModel::deleteDataSet(const QString &id)
{
    if (!current() || m_draft)
        return;
    Project project = *current();
    const auto gone = std::remove_if(project.dataSets.begin(), project.dataSets.end(),
                                     [&](const DataSet &set) { return toQt(set.id) == id; });
    if (gone == project.dataSets.end())
        return;
    project.dataSets.erase(gone, project.dataSets.end());
    if (toQt(project.mainSet) == id) {
        const DataSet *next = project.mainMeasure();
        project.mainSet = next ? next->id : std::string();
    }
    if (!keep(project))
        return;
    m_columns.remove(id);
    if (!hasData())
        setPage(QStringLiteral("import"));
}

void AppModel::adjustColumns()
{
    closeProblem();
    if (!m_draft)
        return;
    if (m_page != QStringLiteral("tidy"))
        showDraft();
    setPage(QStringLiteral("tidy"));
}

void AppModel::closeProblem()
{
    m_problem.clear();
    emit problemChanged();
}

void AppModel::cancelTidy()
{
    const bool wasImporting = isImporting();
    m_draft.reset();
    setTidyError({});
    setPage(!wasImporting && hasData() ? QStringLiteral("chart") : QStringLiteral("import"));
}

bool AppModel::nothingNew() const
{
    int matched = 0;
    for (const auto &column : m_columns.columns()) {
        if (!column.shown || (!column.isJoined() && column.reading.kind == Kind::LeaveOut))
            continue;
        if (!column.isJoined() || !column.match[QStringLiteral("nothingNew")].toBool())
            return false;
        ++matched;
    }
    return m_draft && matched > 0;
}

QString AppModel::tidyText() const
{
    if (!m_draft)
        return tr("This is how the app reads your data. Your records are never changed, only how "
                  "they are read and shown.");
    if (nothingNew())
        return tr("Everything in %1 is in this project, so there is nothing to add.").arg(m_fileName);
    return tr("The app looked at the %1 records in %2 and made a guess for each column. Correct "
              "anything it got wrong, or just carry on.")
        .arg(QLocale().toString(qulonglong(m_draft->rowCount())), m_fileName);
}

QVariantMap AppModel::preview(size_t column) const
{
    constexpr size_t MostRows = 4;
    QStringList values;
    for (size_t row = 0; row < std::min(MostRows, m_draft->rowCount()); ++row)
        values.append(toQt(shortened(simplified(m_draft->cell(row, column)), 40)));
    return {{QStringLiteral("name"), toQt(m_draft->columnNames()[column])},
            {QStringLiteral("values"), values},
            {QStringLiteral("blank"), int(m_draft->rowCount()) - m_draft->facts[column].filled}};
}

QVariantList AppModel::dateColumns() const
{
    QVariantList choices;
    if (m_draft) {
        for (const size_t column : m_draft->dateColumns())
            choices.append(preview(column));
    }
    return choices;
}

QVariantList AppModel::otherColumns() const
{
    constexpr int MostShown = 8; // enough to recognize the rows by
    QVariantList others;
    if (!m_draft)
        return others;
    const auto &dates = m_draft->dateColumns();
    for (size_t i = 0; i < m_draft->columnNames().size() && others.size() < MostShown; ++i) {
        if (std::find(dates.begin(), dates.end(), i) == dates.end())
            others.append(preview(i));
    }
    return others;
}

int AppModel::dateColumn() const
{
    if (!m_draft || !m_draft->dateColumnIsKnown())
        return -1;
    const auto &choices = m_draft->dateColumns();
    return int(std::find(choices.begin(), choices.end(), m_draft->dateColumn()) - choices.begin());
}

void AppModel::setDateColumn(int choice)
{
    if (!m_draft || choice < 0 || size_t(choice) >= m_draft->dateColumns().size() || choice == dateColumn())
        return;
    m_draft->setDateColumn(m_draft->dateColumns()[size_t(choice)]);
    findMatches();
    // What the user already chose for the other columns stays.
    auto columns = m_columns.columns();
    for (int i = 0; i < columns.size(); ++i)
        columns[i].shown = isData(size_t(i));
    putMatches(columns);
    m_columns.setColumns(columns);
}

bool AppModel::isData(size_t column) const
{
    if (m_draft->isDateOrTime(column))
        return false;
    // Until the user has chosen, any of the date columns could be the one.
    const auto &dates = m_draft->dateColumns();
    return m_draft->dateColumnIsKnown() || std::find(dates.begin(), dates.end(), column) == dates.end();
}

QString AppModel::dateText() const
{
    if (!m_draft || !m_draft->dateColumnIsKnown())
        return {};
    const QString dates = toQt(m_draft->columnNames()[m_draft->dateColumn()]);
    if (m_draft->timeColumn() != ImportDraft::None)
        return tr("The date comes from the %1 column, and the time of day from %2.")
            .arg(dates, toQt(m_draft->columnNames()[m_draft->timeColumn()]));
    return tr("The date comes from the %1 column. A date without a time means the whole day.").arg(dates);
}

QStringList AppModel::dateOrders() const
{
    // Only asked when every date in the file could be read two ways.
    if (!m_draft || !m_draft->dateColumnIsKnown() || m_draft->exampleDate().empty())
        return {};
    QStringList orders;
    for (const DateOrder order : {DateOrder::MonthFirst, DateOrder::DayFirst})
        orders.append(QLocale().toString(toQt(readWhen(m_draft->exampleDate(), order).when.day),
                                         QLocale::LongFormat));
    return orders;
}

int AppModel::dateOrder() const
{
    return m_draft && m_draft->dateOrder() ? int(*m_draft->dateOrder()) : -1;
}

void AppModel::setDateOrder(int order)
{
    if (!m_draft || order < 0 || order > 1)
        return;
    m_draft->setDateOrder(DateOrder(order));
    findMatches();
    auto columns = m_columns.columns();
    putMatches(columns);
    m_columns.setColumns(columns);
}

QVariantList AppModel::mainChoices() const
{
    QVariantList choices;
    const auto add = [&](const QString &key, const Reading &reading) {
        if (reading.canBeCharted())
            choices.append(QVariantMap{{QStringLiteral("key"), key}, {QStringLiteral("name"), toQt(reading.name)},
                                       {QStringLiteral("mood"), reading.kind == Kind::Mood}});
    };
    if (const Project *project = current(); project && m_draft) {
        for (const DataSet &set : project->dataSets)
            add(toQt(set.id), set.reading);
    }
    for (const auto &column : m_columns.columns()) {
        if (column.shown && !column.isJoined())
            add(column.key, column.reading);
    }
    return choices;
}

QString AppModel::mainKey() const
{
    const QVariantList choices = mainChoices();
    const DataSet *saved = mainMeasure();
    for (const QString &wanted : {m_mainKey, saved ? toQt(saved->id) : QString()}) {
        for (const QVariant &choice : choices) {
            if (choice.toMap()[QStringLiteral("key")] == wanted)
                return wanted;
        }
    }
    // Mood first, then whatever comes first.
    for (const QVariant &choice : choices) {
        if (choice.toMap()[QStringLiteral("mood")].toBool())
            return choice.toMap()[QStringLiteral("key")].toString();
    }
    return choices.isEmpty() ? QString() : choices.first().toMap()[QStringLiteral("key")].toString();
}

void AppModel::setMainKey(const QString &key)
{
    m_mainKey = key;
    emit tidyChanged();
}

bool AppModel::finishTidy()
{
    if (!current())
        return false;
    const auto &columns = m_columns.columns();
    if (m_draft && !m_draft->dateColumnIsKnown()) {
        setTidyError(tr("Choose which column holds the dates. It is the first question on this page."));
        return false;
    }
    if (m_draft && !m_draft->dateOrder()) {
        setTidyError(tr("Choose how the dates are read. It is the first question on this page."));
        return false;
    }
    if (std::none_of(columns.cbegin(), columns.cend(), [](const ColumnsModel::Column &column) {
            return column.shown && (column.isJoined() || column.reading.kind != Kind::LeaveOut);
        })) {
        setTidyError(tr("Everything is left out. Choose something else for at least one column."));
        return false;
    }
    if (std::any_of(columns.cbegin(), columns.cend(), [](const ColumnsModel::Column &column) {
            return column.shown && column.isJoined() && column.join == Join::Ask;
        })) {
        setTidyError(tr("Some values in the file differ from the ones in the project. Choose which to "
                        "keep, above."));
        return false;
    }
    if (!m_columns.validate(takenNames())) {
        setTidyError(tr("Something above needs correcting. It is marked in red."));
        return false;
    }

    Project project = *current();
    const QString main = mainKey();
    if (m_draft) {
        const auto isAdded = [&columns](size_t i) {
            return columns[int(i)].shown && columns[int(i)].isJoined();
        };
        for (size_t i = 0; i < m_draft->readings.size(); ++i) {
            m_draft->readings[i] = columns[int(i)].reading;
            if (!isAdded(i))
                continue;
            if (m_matches[i]->overlap.nothingNew())
                m_draft->readings[i].kind = Kind::LeaveOut;
            else
                m_draft->readings[i] = project.dataSets[m_matches[i]->set].reading;
        }
        const auto problems = m_draft->check();
        if (!problems.empty()) {
            reject(*m_draft, problems);
            return false;
        }
        for (size_t i = 0; i < m_draft->readings.size(); ++i) {
            if (!isAdded(i))
                continue;
            DataSet &set = project.dataSets[m_matches[i]->set];
            addTo(set, m_draft->records(i, set.reading.kind), columns[int(i)].reading, columns[int(i)].join);
            m_draft->readings[i].kind = Kind::LeaveOut; // so it is not a new data set too
        }
        const std::vector<DataSet> added = finished(*m_draft, m_fileName);
        project.dataSets.insert(project.dataSets.end(), added.begin(), added.end());
        project.mainSet = main.toStdString();
        // The choice of main measure was made before the new data sets had ids.
        for (const auto &column : columns) {
            for (const DataSet &set : added) {
                if (column.key == main && set.reading.name == column.reading.name)
                    project.mainSet = set.id;
            }
        }
    } else {
        for (int i = 0; i < columns.size(); ++i)
            project.dataSets[size_t(i)].reading = columns[i].reading;
        project.mainSet = main.toStdString();
    }
    if (!keep(project))
        return false;
    m_draft.reset();
    setPage(QStringLiteral("chart"));
    return true;
}
