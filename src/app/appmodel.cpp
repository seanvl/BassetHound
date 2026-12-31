// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "entries.h"
#include "spans.h"

#include "answertext.h"
#include "convert.h"
#include "importfile.h"
#include "layertext.h"
#include "medicationtext.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>

#include <algorithm>
#include <utility>

using namespace basset;

static AppModel *theApp = nullptr;

static std::string now()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
}

// The data sets that an import added, or added records to.
static std::vector<std::string> changedSets(const Project &before, const Project &after)
{
    std::vector<std::string> changed;
    for (const DataSet &set : after.dataSets) {
        const DataSet *old = before.find(set.id);
        if (!old || old->records.size() != set.records.size() || old->replaced.size() != set.replaced.size())
            changed.push_back(set.id);
    }
    return changed;
}

AppModel::AppModel(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_store(folder)
    , m_list(m_store, m_projects)
    , m_tidy(m_store, [this] { return std::as_const(*this).current(); })
    , m_layerList([this] { return std::as_const(*this).current(); })
    , m_log([this] { return std::as_const(*this).current(); }, [this](const Project &project) { return keep(project); },
            [this]() -> const Library & { return m_list.library(); },
            [this](const Library &library) {
                const QString error = m_list.setLibrary(library);
                reportNotSaved(error);
                return error.isEmpty();
            })
    , m_check([this] { return std::as_const(*this).current(); })
    , m_yesNo([this] { return std::as_const(*this).current(); }, [this](const Project &project) { return keep(project); })
    , m_groups([this] { return std::as_const(*this).current(); }, [this](const Project &project) { return keep(project); })
{
    theApp = this;
    int unreadable = 0;
    m_projects = m_store.loadAll(&unreadable);
    if (unreadable)
        m_notice = tr("%n project file(s) could not be opened, and were left as they are. A newer "
                      "version of the app may have made them. They are in %1.", nullptr, unreadable)
                       .arg(QDir::toNativeSeparators(folder));
    connect(&m_lookup, &WeatherLookup::finished, this, &AppModel::takeWeather);
    setHealth(HealthReader::create());
    const QString problem = m_list.load();
    if (!problem.isEmpty())
        m_notice += (m_notice.isEmpty() ? QString() : QStringLiteral("\n")) + problem;
    connect(this, &AppModel::projectsChanged, &m_list, &ProjectList::refresh);
    connect(this, &AppModel::measureChanged, &m_layerList, &LayerList::refresh);
    connect(this, &AppModel::measureChanged, &m_yesNo, &YesNoModel::refresh);
    connect(this, &AppModel::measureChanged, &m_groups, &GroupsModel::refresh);
    connect(this, &AppModel::projectChanged, &m_log, &LogModel::refresh);
    connect(&m_tidy, &TidyModel::rejected, this, [this](const QVariantMap &problem) {
        m_problem = problem;
        emit problemChanged();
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

Reading AppModel::measureReading() const
{
    const DataSet *set = mainMeasure();
    return !set ? Reading() : asGroups() ? set->reading.asMood() : chartReading(*set);
}

Series AppModel::measureSeries(int days) const
{
    const DataSet *set = mainMeasure();
    const Series all = set ? Series::from(daily(set->records, measureReading())) : Series();
    return days > 0 ? all.last(size_t(days)) : all;
}

Day AppModel::today()
{
    // Where the day has already changed, NASA's may not have.
    return fromQt(std::min(QDate::currentDate(), QDateTime::currentDateTimeUtc().date()));
}

QVariantList AppModel::layers() const
{
    QVariantList list;
    for (const ChartItem &item : shownLayers()) {
        const auto *lookedUp = std::get_if<Layer>(&item);
        list.append(QVariantMap{{QStringLiteral("key"), toQt(itemKey(item))},
                                {QStringLiteral("name"), ChartLayer::nameOf(*current(), item)},
                                {QStringLiteral("delay"), lookedUp ? LayerText::delay(*lookedUp) : QString()},
                                {QStringLiteral("weather"), isWeather(item)},
                                {QStringLiteral("lookedUp"), lookedUp != nullptr}});
    }
    return list;
}

std::vector<ChartItem> AppModel::shownLayers() const
{
    const Project *project = current();
    return project ? project->shownLayers() : std::vector<ChartItem>();
}

std::optional<ChartLayer> AppModel::layer(const ChartItem &item, Day from, Day to) const
{
    const Project *project = current();
    return project ? ChartLayer::of(*project, item, from, to) : std::nullopt;
}

QString AppModel::cityName() const
{
    const Project *project = current();
    return project && project->city ? toQt(project->city->name) : QString();
}

bool AppModel::showDots() const
{
    const Project *project = current();
    return project && project->showDots;
}

void AppModel::setShowDots(bool show)
{
    if (!current() || current()->showDots == show)
        return;
    Project project = *current();
    project.showDots = show;
    keep(project);
}

bool AppModel::asYesNo() const
{
    const Project *project = current();
    return project && project->opensAsYesNo();
}

void AppModel::setAsYesNo(bool yesNo)
{
    if (asYesNo() != yesNo)
        setView(yesNo ? View::YesNo : View::OverTime);
}

bool AppModel::asGroups() const
{
    const Project *project = current();
    return project && project->shownView() == View::Groups;
}

void AppModel::setAsGroups(bool groups)
{
    if (asGroups() != groups)
        setView(groups ? View::Groups : View::OverTime);
}

void AppModel::setView(View view)
{
    if (!current())
        return;
    Project project = *current();
    project.view = view;
    if (project.shownView() == view)
        keep(project);
}

bool AppModel::weatherAllowed() const
{
    const Project *project = current();
    return project && project->mayAskNasa;
}

QString AppModel::weatherPlace() const
{
    const Project *project = current();
    return project && project->city ? LayerText::where(roughly(project->city->place)) : QString();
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
    for (const City &city : m_foundCities) {
        // The place tells apart two cities with the same name.
        list.append(QVariantMap{{QStringLiteral("name"), toQt(city.name)},
                                {QStringLiteral("where"), LayerText::where(city.place)}});
    }
    return list;
}

void AppModel::chooseCity(int index)
{
    if (!current() || index < 0 || size_t(index) >= m_foundCities.size())
        return;
    Project project = *current();
    project.city = m_foundCities[size_t(index)];
    keep(project);
}

void AppModel::allowWeather()
{
    if (!current() || current()->mayAskNasa)
        return;
    Project project = *current();
    project.mayAskNasa = true;
    keep(project);
}

void AppModel::addLayer(const QString &key)
{
    const auto item = itemFromKey(key.toStdString());
    if (!item || !current() || current()->shows(*item) || !mayShow(*item))
        return;
    Project project = *current();
    const auto shown = project.shownLayers();
    QString message;
    if (int(shown.size()) >= m_layerList.limit()) {
        project.layers.erase(std::find(project.layers.begin(), project.layers.end(), shown.back()));
        message = tr("%1 was taken off, because the chart holds %2 at this size.")
                      .arg(ChartLayer::nameOf(project, shown.back())).arg(m_layerList.limit());
    }
    project.layers.insert(project.layers.begin(), *item); // where it is seen at once
    if (keep(project))
        m_layerList.setMessage(message);
}

void AppModel::removeLayer(const QString &key)
{
    const auto item = itemFromKey(key.toStdString());
    if (!item || !current() || !current()->shows(*item))
        return;
    Project project = *current();
    project.layers.erase(std::find(project.layers.begin(), project.layers.end(), *item));
    if (keep(project))
        m_layerList.setMessage({});
}

bool AppModel::mayShow(const ChartItem &item) const
{
    const Project *project = current();
    if (!project || !project->canShow(item))
        return false;
    return std::holds_alternative<std::string>(item) || (project->city && (project->mayAskNasa || !isWeather(item)));
}

void AppModel::finishChoosing()
{
    if (!current() || !m_layerList.isAsking())
        return;
    Project project = *current();
    project.layers = m_layerList.chosen();
    project.layers.erase(std::remove_if(project.layers.begin(), project.layers.end(), [&](const ChartItem &item) {
        return !current()->shows(item) && !mayShow(item);
    }), project.layers.end());
    if (project.layers != current()->layers && !keep(project))
        return;
    m_layerList.stopAsking();
    setPage(QStringLiteral("chart"));
}

void AppModel::lookUpWeather()
{
    const Project *project = current();
    std::optional<DayRange> days;
    if (project && project->city && project->mayAskNasa
        && std::any_of(project->layers.begin(), project->layers.end(),
                       [](const ChartItem &item) { return isWeather(item); })) {
        if (const auto recorded = project->recordedDays())
            days = weatherToAsk(project->weather, project->city->place, *recorded, today());
    }
    m_weatherError.clear();
    if (days)
        m_lookup.start(m_current, project->city->place, *days);
    else
        m_lookup.stop();
    emit weatherChanged();
}

void AppModel::takeWeather(const WeatherLookup::Result &result)
{
    if (!current() || m_current != result.project)
        return;
    if (!result.weather) {
        m_weatherError = result.error;
        emit weatherChanged();
        return;
    }
    Project project = *current();
    Weather fresh = *result.weather;
    fresh.asked = today();
    addWeather(project.weather, std::move(fresh));
    keep(project);
}

QVariantMap AppModel::layerAnswer(const QString &key, int days) const
{
    const Project *project = current();
    const DataSet *set = mainMeasure();
    const auto item = itemFromKey(key.toStdString());
    const Series series = measureSeries(days);
    if (!set || !item || !project->shows(*item) || !project->canShow(*item) || series.values.empty())
        return {};

    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const auto layer = ChartLayer::of(*project, *item, from, to);
    // Late weather is explained in another way, but a data set without records on these
    // dates gets the answer that there is not enough.
    if (!layer || (layer->values.empty() && std::holds_alternative<Layer>(*item)))
        return {};
    if (layer->form == ChartLayer::Form::Doses)
        return MedicationText::of(*project, *set, *layer, series);
    return AnswerText::of(*project, *set, *layer, series, asGroups());
}

void AppModel::changeMedication(const QString &key, const std::function<void(MedicationChoices &)> &change)
{
    const auto item = itemFromKey(key.toStdString());
    const auto *id = item ? std::get_if<std::string>(&*item) : nullptr;
    if (!id || !current())
        return;
    Project project = *current();
    for (DataSet &set : project.dataSets) {
        if (set.id != *id || set.reading.kind != Kind::Medication)
            continue;
        change(set.reading.medication);
        keep(project);
        return;
    }
}

void AppModel::setByDose(const QString &key, bool byDose)
{
    changeMedication(key, [byDose](MedicationChoices &choices) { choices.byDose = byDose; });
}

void AppModel::setUnmarked(const QString &key, int unmarked)
{
    if (unmarked >= int(Unmarked::Unknown) && unmarked <= int(Unmarked::Skipped))
        changeMedication(key, [unmarked](MedicationChoices &choices) { choices.unmarked = Unmarked(unmarked); });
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
    lookUpWeather();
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
    m_layerList.clear();
    Project project;
    project.id = newId();
    project.name = wanted.toStdString();
    project.created = now();
    project.description = description.trimmed().toStdString();
    if (keep(project)) {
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
    m_layerList.clear();
    m_list.opened(id);
    emit projectChanged();
    emit measureChanged();
    lookUpWeather();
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
    lookUpWeather(); // stops one for the deleted project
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
                    newDataSets(draft, QFileInfo(file).fileName()),
                    City{"Oslo, Norway", {59.91, 10.75}}, {}, false, {}}; // as in tools/make_samples.py
    if (const DataSet *main = project.mainMeasure())
        project.mainSet = main->id;
    if (old) { // its data comes back, and what was said about it stays
        project.id = old->id;
        project.description = old->description;
        project.layers = old->layers;
        project.savedLayers = old->savedLayers;
        project.mayAskNasa = old->mayAskNasa;
        project.showDots = old->showDots;
        project.view = old->view;
        project.yesRules = old->yesRules;
        project.otherRules = old->otherRules;
        project.weather = old->weather;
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
    m_tidy.stop();
    m_layerList.clear();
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

void AppModel::showLog()
{
    if (!current())
        return;
    m_log.clear();
    setPage(QStringLiteral("log"));
}

void AppModel::showEntries(const QString &id)
{
    if (m_log.list(id))
        setPage(QStringLiteral("entries"));
}

void AppModel::logInto(const QString &id)
{
    m_log.clear();
    m_log.setShowing(id);
    m_log.setFromEntries(true);
    setPage(QStringLiteral("log"));
}

void AppModel::backToData()
{
    // What was changed on that screen and not saved yet is still there.
    if (current() && !m_tidy.isImporting() && m_tidy.columns()->columns().size() == qsizetype(current()->dataSets.size()))
        setPage(QStringLiteral("tidy"));
    else
        editData();
}

void AppModel::importFile(const QUrl &file)
{
    if (m_tidy.read(file))
        setPage(QStringLiteral("tidy"));
}

void AppModel::setHealth(std::unique_ptr<HealthReader> reader)
{
    m_health = std::move(reader);
    if (m_health)
        connect(m_health.get(), &HealthReader::finished, this, &AppModel::takeHealth);
}

void AppModel::importHealth(bool mood, bool sleep, bool steps, bool medications)
{
    if (!m_health || healthLoading() || !current())
        return;
    m_isCheck = false;
    readHealth({mood, sleep, steps, medications});
}

void AppModel::checkHealth()
{
    const auto kinds = current() ? CheckModel::kindsIn(*current()) : std::nullopt;
    if (!m_health || healthLoading() || !kinds)
        return;
    m_isCheck = true;
    readHealth(*kinds);
}

void AppModel::readHealth(HealthReader::Kinds kinds)
{
    m_healthProject = m_current;
    m_healthPage = m_page;
    emit healthChanged();
    m_health->start(kinds);
}

void AppModel::finishCheck()
{
    const auto project = m_check.finished();
    if (project && keep(*project))
        setPage(QStringLiteral("chart"));
}

void AppModel::takeHealth(const HealthRecords &records, const QString &error)
{
    const QString project = std::exchange(m_healthProject, {});
    emit healthChanged();
    // The user may have gone somewhere else in the meantime.
    if (project != m_current || m_page != m_healthPage)
        return;
    if (m_isCheck && error.isEmpty() && m_check.read(records)) {
        setPage(QStringLiteral("check"));
        return;
    }
    // Why there is nothing to read is the same for both.
    if (m_tidy.read(records, error))
        setPage(QStringLiteral("tidy"));
}

void AppModel::editData()
{
    if (!current())
        return;
    m_tidy.showSaved();
    setPage(QStringLiteral("tidy"));
}

void AppModel::deleteDataSet(const QString &id)
{
    if (!current() || m_tidy.isImporting())
        return;
    Project project = *current();
    const auto gone = std::remove_if(project.dataSets.begin(), project.dataSets.end(),
                                     [&](const DataSet &set) { return toQt(set.id) == id; });
    if (gone == project.dataSets.end())
        return;
    project.dataSets.erase(gone, project.dataSets.end());
    project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), ChartItem(id.toStdString())),
                         project.layers.end());
    if (toQt(project.mainSet) == id) {
        const DataSet *next = project.mainMeasure();
        project.mainSet = next ? next->id : std::string();
    }
    if (!keep(project))
        return;
    m_tidy.columns()->remove(id);
    if (!hasData())
        setPage(QStringLiteral("import"));
}

static const DataSet *loggedAs(const Project *project, const QString &id, const QString &name)
{
    for (const DataSet &set : project ? project->dataSets : std::vector<DataSet>()) {
        if (toQt(set.id) != id && toQt(set.reading.name).compare(name.simplified(), Qt::CaseInsensitive) == 0)
            return project->find(set.id);
    }
    return nullptr;
}

static bool canBeCounted(const DataSet &set)
{
    return set.source.empty() && !holdsSpans(set) && !set.reading.isAboutMood()
        && (set.reading.kind == Kind::YesNo || (set.reading.kind == Kind::Number && set.reading.entry == Entry::Count));
}

QVariantMap AppModel::sameName(const QString &id, const QString &name) const
{
    const DataSet *set = current() ? current()->find(id.toStdString()) : nullptr;
    const DataSet *logged = loggedAs(current(), id, name);
    if (!set || !logged || !canBeCounted(*logged))
        return {};
    return {{QStringLiteral("text"), tr("You also log %1 here: %2 from %3, and %4 logged here. Put them together?")
                                         .arg(toQt(logged->reading.name), QLocale().toString(qulonglong(set->records.size())),
                                              toQt(set->source), QLocale().toString(qulonglong(logged->records.size())))}};
}

QString AppModel::countDoses(const QString &id, const QString &name, int together)
{
    const QString wanted = name.simplified();
    if (wanted.isEmpty())
        return tr("Type a name.");
    if (!current() || m_tidy.isImporting())
        return {};
    const DataSet *logged = loggedAs(current(), id, wanted);
    if (logged && !canBeCounted(*logged))
        return tr("Something else is called %1. Type a different name.").arg(toQt(logged->reading.name));
    if (logged && together < 0)
        return tr("Choose whether to put them together.");
    if (logged && together == 0)
        return tr("Type a different name, so that you can tell them apart.");
    Project project = *current();
    const auto set = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                  [&](const DataSet &other) { return toQt(other.id) == id; });
    if (set == project.dataSets.end() || set->reading.kind != Kind::Medication)
        return {};
    basset::countDoses(*set);
    set->reading.name = wanted.toStdString();
    const std::string kept = set->id;
    const std::string joined = logged ? logged->id : std::string();
    const bool wasOneTap = logged && m_log.isOneTap(*logged);
    if (logged) {
        addLogged(*set, *logged);
        auto &layers = project.layers;
        const bool isOn = project.shows(kept) || project.shows(joined);
        const auto place = std::find_if(layers.begin(), layers.end(), [&](const ChartItem &item) {
            return item == ChartItem(kept) || item == ChartItem(joined);
        });
        const auto at = place - layers.begin();
        layers.erase(std::remove_if(place, layers.end(), [&](const ChartItem &item) {
            return item == ChartItem(kept) || item == ChartItem(joined);
        }), layers.end());
        if (project.mainSet == joined)
            project.mainSet = kept;
        else if (isOn)
            layers.insert(layers.begin() + at, ChartItem(kept));
        project.dataSets.erase(std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                            [&](const DataSet &other) { return other.id == joined; }));
    }
    if (!keep(project))
        return tr("This was not saved, and nothing has changed.");
    if (!joined.empty()) {
        // What was one tap away still is.
        Library library = m_list.library();
        if (library.oneTap) {
            std::replace(library.oneTap->begin(), library.oneTap->end(), joined, kept);
            reportNotSaved(m_list.setLibrary(library));
        } else if (wasOneTap) {
            m_log.setOneTap(toQt(kept), true);
        }
        m_tidy.columns()->remove(toQt(joined));
    }
    m_tidy.showAgain(*current()->find(kept));
    return {};
}

void AppModel::makeMedication(const QString &id)
{
    if (!current() || m_tidy.isImporting())
        return;
    Project project = *current();
    for (DataSet &set : project.dataSets) {
        if (toQt(set.id) != id || !cameAsMedication(set))
            continue;
        basset::makeMedication(set);
        if (project.mainSet == set.id)
            project.mainSet.clear();
        const DataSet changed = set;
        if (keep(project))
            m_tidy.showAgain(changed);
        return;
    }
}

void AppModel::adjustColumns()
{
    closeProblem();
    if (!m_tidy.isImporting())
        return;
    if (m_page != QStringLiteral("tidy"))
        m_tidy.showDraft();
    setPage(QStringLiteral("tidy"));
}

void AppModel::closeProblem()
{
    m_problem.clear();
    emit problemChanged();
}

void AppModel::cancelTidy()
{
    const bool wasImporting = m_tidy.isImporting();
    m_tidy.cancel();
    setPage(!wasImporting && hasData() ? QStringLiteral("chart") : QStringLiteral("import"));
}

bool AppModel::finishTidy()
{
    const auto project = m_tidy.finished();
    if (!project)
        return false;
    const Project before = *current();
    if (!keep(*project))
        return false;
    const bool imported = m_tidy.isImporting();
    const QString file = m_tidy.fileName();
    m_tidy.stop();
    const bool asks = imported && m_layerList.ask(file, changedSets(before, *project), m_tidy.goalLayer());
    setPage(asks ? QStringLiteral("choose") : QStringLiteral("chart"));
    return true;
}
