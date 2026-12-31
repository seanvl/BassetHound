// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "answertext.h"
#include "convert.h"
#include "importfile.h"
#include "layertext.h"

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

AppModel::AppModel(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_store(folder)
    , m_list(m_store, m_projects)
    , m_tidy(m_store, [this] { return std::as_const(*this).current(); })
{
    theApp = this;
    int unreadable = 0;
    m_projects = m_store.loadAll(&unreadable);
    if (unreadable)
        m_notice = tr("%n project file(s) could not be opened, and were left as they are. A newer "
                      "version of the app may have made them. They are in %1.", nullptr, unreadable)
                       .arg(QDir::toNativeSeparators(folder));
    connect(&m_lookup, &WeatherLookup::finished, this, &AppModel::takeWeather);
    const QString problem = m_list.load();
    if (!problem.isEmpty())
        m_notice += (m_notice.isEmpty() ? QString() : QStringLiteral("\n")) + problem;
    connect(this, &AppModel::projectsChanged, &m_list, &ProjectList::refresh);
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

Series AppModel::measureSeries(int days) const
{
    const DataSet *set = mainMeasure();
    const Series all = set ? Series::from(daily(set->records, set->reading)) : Series();
    return days > 0 ? all.last(size_t(days)) : all;
}

Day AppModel::today()
{
    // Where the day has already changed, NASA's may not have.
    return fromQt(std::min(QDate::currentDate(), QDateTime::currentDateTimeUtc().date()));
}

QVariantList AppModel::layers() const
{
    const Project *project = current();
    QVariantList list;
    const auto add = [&](Layer layer, bool shown) {
        list.append(QVariantMap{{QStringLiteral("key"), toQt(layerKey(layer))},
                                {QStringLiteral("name"), LayerText::name(layer)},
                                {QStringLiteral("hint"), LayerText::hint(layer)},
                                {QStringLiteral("delay"), LayerText::delay(layer)},
                                {QStringLiteral("weather"), isWeather(layer)},
                                {QStringLiteral("shown"), shown}});
    };
    // Those on the chart come first, in the same order.
    for (const Layer layer : shownLayers())
        add(layer, true);
    for (const Layer layer : AllLayers) {
        if (!project || !project->shows(layer))
            add(layer, false);
    }
    return list;
}

std::vector<Layer> AppModel::shownLayers() const
{
    const Project *project = current();
    return project ? project->layers : std::vector<Layer>();
}

DailyValues AppModel::layerValues(Layer layer, Day from, Day to) const
{
    const Project *project = current();
    if (!project || !project->city)
        return {};
    if (layer == Layer::Daylight)
        return daylightHours(from, to, project->city->place);
    const Weather *weather = weatherAt(project->weather, project->city->place);
    if (!weather)
        return {};
    const auto found = weather->figures.find(layer);
    if (found == weather->figures.end())
        return {};
    const LayerText::Shown shown = LayerText::shownAs(layer);
    DailyValues values;
    for (auto it = found->second.lower_bound(from); it != found->second.end() && !(to < it->first); ++it)
        values.emplace_hint(values.end(), it->first, it->second * shown.factor + shown.offset);
    return values;
}

QString AppModel::cityName() const
{
    const Project *project = current();
    return project && project->city ? toQt(project->city->name) : QString();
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
    const auto layer = layerFromKey(key.toStdString());
    if (!layer || !current() || !current()->city || current()->shows(*layer)
        || (isWeather(*layer) && !current()->mayAskNasa))
        return;
    Project project = *current();
    project.layers.push_back(*layer);
    keep(project);
}

void AppModel::removeLayer(const QString &key)
{
    const auto layer = layerFromKey(key.toStdString());
    if (!layer || !current() || !current()->shows(*layer))
        return;
    Project project = *current();
    project.layers.erase(std::find(project.layers.begin(), project.layers.end(), *layer));
    keep(project);
}

void AppModel::lookUpWeather()
{
    const Project *project = current();
    std::optional<DayRange> days;
    if (project && project->city && project->mayAskNasa
        && std::any_of(project->layers.begin(), project->layers.end(), isWeather)) {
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
    const auto layer = layerFromKey(key.toStdString());
    const Series series = measureSeries(days);
    if (!set || !layer || !project->shows(*layer) || series.values.empty())
        return {};

    const Day from = series.firstDay;
    const Day to = series.dayAt(series.values.size() - 1);
    const DailyValues other = layerValues(*layer, from, to);
    if (other.empty())
        return {};
    return AnswerText::of(*project, *set, *layer, series, other);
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

void AppModel::importFile(const QUrl &file)
{
    if (m_tidy.read(file))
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
    if (!project || !keep(*project))
        return false;
    m_tidy.stop();
    setPage(QStringLiteral("chart"));
    return true;
}
