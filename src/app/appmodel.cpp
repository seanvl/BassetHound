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
#include "recipes.h"
#include "recipetext.h"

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

AppModel::AppModel(const QString &folder, const QString &recipes, QObject *parent)
    : QObject(parent)
    , m_store(folder)
    , m_list(m_store, m_store.projects())
    , m_healthSaver(m_store, [this]() -> const Library & { return m_list.library(); },
                    [this](const Library &library) {
                        const QString error = m_list.setLibrary(library);
                        reportNotSaved(error);
                        return error.isEmpty();
                    })
    , m_myData(m_store, [this] { return current(); })
    , m_myDataList([this] { return m_myData.items(); })
    , m_offerList([this] { return m_myData.offered(); }, true)
    , m_tidy(m_store, [this] { return current(); })
    , m_chartSettings(folder)
    , m_layerList([this] { return current(); })
    , m_chartList([this] { return current(); }, [this] { return m_layerList.limit(); },
                  [this](const ChartItem &item) { return m_layerList.isNew(item); })
    , m_log([this] { return current(); }, [this](const Project &project) { return keep(project); },
            [this]() -> const Library & { return m_list.library(); },
            [this](const Library &library) {
                const QString error = m_list.setLibrary(library);
                reportNotSaved(error);
                return error.isEmpty();
            },
            [this](const QString &name) {
                const auto offered = current() ? m_store.heldFor(*current()) : QList<ProjectStore::Held>();
                return std::any_of(offered.begin(), offered.end(), [&](const ProjectStore::Held &held) {
                    return !held.memory && held.name.compare(name, Qt::CaseInsensitive) == 0;
                });
            },
            [this](const QString &id) {
                const auto held = m_store.held(id.toStdString());
                QStringList left;
                if (held && held->summary.records <= 1 && held->projects.isEmpty() && held->deletedProjects.isEmpty())
                    m_store.erase(id, &left);
                m_myData.refresh();
            })
    , m_logList([this] { return m_log.things(); })
    , m_entryList(m_log)
    , m_memory({[this] { return current(); }, [this](const Project &project) { return keep(project); },
                [this](int days) { return measureSeries(days); }, [this] { return measureReading(); },
                [this](int days) { return shownDays(days); },
                [this](const std::string &id) { return m_store.read(id); }})
    , m_dataList([this] { return current(); }, *m_tidy.columns(), [this] { return m_memory.items(); })
    , m_check([this] { return current(); }, [this] { return m_store.projects(); })
    , m_yesNo([this] { return current(); }, [this](const Project &project) { return keep(project); })
    , m_groups([this] { return current(); }, [this](const Project &project) { return keep(project); })
    , m_wizard(m_tidy, m_groups, [this] { return current(); })
    , m_recipes(recipes.isEmpty() ? QDir(folder).filePath(QStringLiteral("Recipes")) : recipes,
                {[this] { return current(); }, [this](const Project &project) { return keep(project); },
                 [this](Project &project) { m_store.workOut(project); }})
{
    theApp = this;
    m_notice = m_store.notice();
    connect(&m_lookup, &WeatherLookup::finished, this, &AppModel::takeWeather);
    setHealth(HealthReader::create());
    const QString problem = m_list.load();
    if (!problem.isEmpty())
        m_notice += (m_notice.isEmpty() ? QString() : QStringLiteral("\n")) + problem;
    connect(this, &AppModel::projectsChanged, &m_list, &ProjectList::refresh);
    connect(this, &AppModel::projectsChanged, &m_myData, &MyDataModel::refresh);
    connect(this, &AppModel::projectChanged, &m_myData, &MyDataModel::refresh);
    connect(&m_log, &LogModel::changed, &m_logList, [this] { // on other screens, nobody looks
        if (m_page == QStringLiteral("log"))
            m_logList.refresh();
        else if (m_page == QStringLiteral("entries"))
            m_entryList.refresh();
    });
    connect(&m_myData, &MyDataModel::changed, &m_myDataList, [this] { // on other screens, nobody looks
        if (m_page == QStringLiteral("mydata"))
            m_myDataList.refresh();
        else if (m_page == QStringLiteral("import"))
            m_offerList.refresh();
    });
    connect(this, &AppModel::measureChanged, &m_layerList, &LayerList::refresh);
    connect(&m_layerList, &LayerList::changed, &m_chartList, &ChartList::refresh);
    connect(this, &AppModel::measureChanged, &m_yesNo, &YesNoModel::refresh);
    connect(this, &AppModel::measureChanged, &m_groups, &GroupsModel::refresh);
    connect(this, &AppModel::measureChanged, &m_wizard, &WizardModel::changed); // the answers
    connect(this, &AppModel::projectChanged, &m_log, &LogModel::refresh);
    connect(this, &AppModel::projectChanged, &m_dataList, &DataList::refresh);
    connect(this, &AppModel::projectChanged, &m_recipes, &RecipesModel::changed);
    connect(this, &AppModel::measureChanged, &m_memory, &MemoryModel::refresh);
    connect(&m_yesNo, &YesNoModel::changed, &m_memory, &MemoryModel::changed); // its dates
    connect(&m_memory, &MemoryModel::pageWanted, this, [this](const QString &page) {
        if (page == QStringLiteral("data"))
            backToData();
        else if (page == QStringLiteral("log") || (page == QStringLiteral("chart") && !hasData()))
            showLog();
        else
            setPage(page);
    });
    connect(&m_chartSettings, &ChartSettings::notSaved, this, &AppModel::reportNotSaved);
    connect(&m_healthSaver, &HealthSaver::changed, &m_log, &LogModel::refresh);
    m_log.setHealthSaver(&m_healthSaver);
    m_healthSaver.setWriter(HealthWriter::create()); // and does what was left from last time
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

const Project *AppModel::current() const
{
    return m_store.find(m_current);
}

void AppModel::setPage(const QString &page)
{
    if (page == m_page)
        return;
    m_page = page;
    // Counting something from memory is for the answer that the user is looking at.
    m_memory.clear();
    // These changed while nobody looked.
    if (page == QStringLiteral("mydata"))
        m_myDataList.refresh();
    else if (page == QStringLiteral("log"))
        m_logList.refresh();
    else if (page == QStringLiteral("import"))
        m_offerList.startOver();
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
    for (const Project &project : m_store.projects()) {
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
    return !set ? Reading() : asGroups() ? set->reading.asMood() : basset::measureReading(*set);
}

DailyValues AppModel::measureDays() const
{
    const DataSet *set = mainMeasure();
    return set ? basset::measureDays(*current(), *set, measureReading()) : DailyValues();
}

Series AppModel::measureSeries(int days) const
{
    const Series all = mainMeasure() ? Series::from(measureDays()) : Series();
    return days > 0 ? all.last(size_t(days)) : all;
}

std::optional<DayRange> AppModel::shownDays(int days) const
{
    if (asYesNo())
        return m_yesNo.isGrouped() || m_yesNo.rows().empty() ? std::nullopt : std::optional(DayRange{m_yesNo.from(), m_yesNo.to()});
    const Series series = measureSeries(days);
    return series.values.empty() ? std::nullopt
                                 : std::optional(DayRange{series.firstDay, series.dayAt(series.values.size() - 1)});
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
    if (!item || !current())
        return;
    Project project = *current();
    const bool comesBack = project.canBringBack(*item);
    if (comesBack) {
        for (DataSet &set : project.dataSets) {
            if (ChartItem(set.id) == *item) {
                set.reading.kind = *set.reading.keptKind;
                set.reading.keptKind.reset();
            }
        }
        // Its old place on the chart is no reason to stop.
        project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), *item), project.layers.end());
    } else if (project.shows(*item) || !mayShow(*item)) {
        return;
    }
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

void AppModel::setHoursAfterDose(const QString &key, int hours)
{
    if (AfterChoices::isHours(hours))
        changeMedication(key, [hours](MedicationChoices &choices) { choices.after.hours = hours; });
}

void AppModel::setMorningUntil(const QString &key, int hour)
{
    if (AfterChoices::isMorningUntil(hour))
        changeMedication(key, [hour](MedicationChoices &choices) { choices.after.morningUntil = hour; });
}

void AppModel::reportNotSaved(const QString &error)
{
    if (error.isEmpty())
        return;
    m_problem = {{QStringLiteral("title"), tr("This was not saved")}, {QStringLiteral("text"), error}};
    emit problemChanged();
}

bool AppModel::keepJoined(const Project &project, const std::string &kept, const std::string &joined)
{
    const QString error = m_store.saveJoined(project, kept, joined);
    reportNotSaved(error);
    if (error.isEmpty())
        allChanged();
    return error.isEmpty();
}

bool AppModel::keep(const Project &project, const QString &imported)
{
    const std::string id = project.id;
    const QString error = m_store.save(m_healthSaver.prepared(project), imported);
    if (!error.isEmpty()) {
        reportNotSaved(error);
        return false;
    }
    m_current = toQt(id);
    allChanged();
    m_healthSaver.projectSaved();
    return true;
}

void AppModel::allChanged()
{
    if (m_beforeSeveral) { // it would undo this too
        m_beforeSeveral.reset();
        m_severalDone.clear();
        emit severalChanged();
    }
    emit projectsChanged();
    emit projectChanged();
    emit measureChanged();
    lookUpWeather();
}

QString AppModel::nameProblem(const QString &wanted, const QString &self) const
{
    if (wanted.isEmpty())
        return tr("Type a name for the project, such as My mood.");
    for (const Project &project : m_store.projects()) {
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
    m_memory.startOver();
    m_layerList.clear();
    m_chartList.startOver();
    m_wizard.clear();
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
    if (const Project *project = m_store.find(id)) {
        Project edited = *project;
        edited.name = wanted.toStdString();
        edited.description = description.trimmed().toStdString();
        const QString error = m_store.save(edited);
        if (!error.isEmpty())
            return error;
    }
    emit projectsChanged();
    emit projectChanged();
    return {};
}

void AppModel::openProject(const QString &id)
{
    m_current = id;
    m_memory.startOver();
    m_layerList.clear();
    m_chartList.startOver();
    m_wizard.clear();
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
    lookUpWeather(); // stops one for the deleted project
    emit projectsChanged();
    emit projectChanged();
}

void AppModel::bringBackProject(const QString &id)
{
    for (const ProjectStore::Deleted &project : m_store.deletedProjects()) {
        if (project.id != id)
            continue;
        // Another project can have its name by now.
        QString name = project.name;
        for (int n = 2; !nameProblem(name, id).isEmpty(); ++n)
            name = project.name + u' ' + QString::number(n);
        reportNotSaved(m_store.bringBack(id, name));
        allChanged();
        return;
    }
}

void AppModel::useCopy()
{
    const QString error = m_store.useCopy();
    reportNotSaved(error);
    if (error.isEmpty())
        setNotice(m_store.notice());
    allChanged();
}

void AppModel::showMyData()
{
    setNotice({});
    m_myDataList.startOver();
    setPage(QStringLiteral("mydata"));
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
    for (const Project &project : m_store.projects()) {
        if (toQt(project.name) != name)
            continue;
        if (!project.dataSets.empty())
            return openProject(toQt(project.id));
        old = &project;
    }
    for (const ProjectStore::Deleted &project : m_store.deletedProjects()) {
        if (!old && project.name == name) { // no need for a second one
            bringBackProject(project.id);
            return openSample();
        }
    }
    if (old) {
        // What was only taken out is still in My data.
        QStringList own;
        for (const ProjectStore::Held &held : m_store.heldFor(*old)) {
            if (held.onlyIn == toQt(old->id))
                own.append(held.id);
        }
        m_current = toQt(old->id);
        if (!own.isEmpty() && useData(own).isEmpty()) {
            m_layerList.clear();
            m_wizard.clear();
            m_list.opened(m_current);
            return setPage(QStringLiteral("chart"));
        }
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
        project.memories = old->memories;
        project.recipes = old->recipes;
    }
    m_memory.startOver();
    // Nobody wants made-up data among their own.
    for (DataSet &set : project.dataSets)
        set.onlyIn = project.id;
    if (keep(project, QFileInfo(file).fileName())) {
        m_list.opened(m_current);
        setPage(QStringLiteral("chart"));
    }
}

void AppModel::showProjects()
{
    m_tidy.stop();
    m_layerList.clear();
    m_wizard.clear();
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
    m_logList.startOver();
    setPage(QStringLiteral("log"));
}

void AppModel::showEntries(const QString &id)
{
    if (!m_log.list(id))
        return;
    m_entryList.startOver();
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
    if (!current())
        return;
    // The same one stays picked.
    m_tidy.showSaved();
    m_dataList.refresh();
    setPage(QStringLiteral("data"));
}

void AppModel::importFile(const QUrl &file)
{
    if (m_tidy.read(file))
        showDraft();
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
    m_healthHad = m_healthSaver.savedIds();
    emit healthChanged();
    m_health->start(kinds);
}

QStringList AppModel::useRecipe(const QByteArray &text)
{
    const QStringList mistakes = mistakesIn(text);
    if (current() && mistakes.isEmpty())
        keep(withRecipe(*current(), *Json::read({text.constData(), size_t(text.size())})));
    return mistakes;
}

void AppModel::showRecipes()
{
    if (!current())
        return;
    m_recipes.open();
    setPage(QStringLiteral("recipes"));
}

void AppModel::leaveRecipes()
{
    // The screen for managing data would show the way of showing it that was there before.
    if (m_recipes.hasChanged())
        editData();
    else
        backToData();
}

void AppModel::finishCheck()
{
    const auto project = m_check.finished();
    if (project && keep(*project, tr("Apple Health")))
        setPage(QStringLiteral("chart"));
}

void AppModel::takeHealth(const HealthRecords &all, const QString &error)
{
    const QString project = std::exchange(m_healthProject, {});
    emit healthChanged();
    // The user may have gone somewhere else in the meantime.
    if (project != m_current || m_page != m_healthPage)
        return;
    // What this app saved there itself is here already.
    HealthRecords records = all;
    const std::set<std::string> ours = m_healthSaver.ids(project);
    // No mood at all most likely means that the app may not read them, and not that they are gone.
    std::set<std::string> missing = records.moods.empty() ? std::set<std::string>() : m_healthHad;
    for (const auto &mood : records.moods)
        missing.erase(mood.id);
    records.moods.erase(std::remove_if(records.moods.begin(), records.moods.end(),
                                       [&](const HealthRecords::Mood &mood) { return ours.count(mood.id) > 0; }),
                        records.moods.end());
    // Nothing at all most likely means that the app is not allowed to read it.
    m_pieces = piecesOf(records);
    m_piecesUntil = records.today;
    if (m_isCheck && error.isEmpty() && !all.isEmpty() && m_check.read(records, missing)) {
        if (!all.plansKnown)
            reportNoPlans();
        // When a medication was due is no news to decide about, so it is saved right away.
        if (const auto project = m_check.withPlans())
            keep(*project);
        keepPieces();
        if (!current()->recipes.empty())
            allChanged(); // its days can be others now
        setPage(QStringLiteral("check"));
        return;
    }
    // Why there is nothing to read is the same for both.
    if (m_tidy.read(records, error)) {
        if (!all.plansKnown)
            reportNoPlans();
        showDraft();
    }
}

void AppModel::reportNoPlans()
{
    m_problem = {{QStringLiteral("title"), tr("Apple Health did not say when doses were due")},
                 {QStringLiteral("text"), tr("The doses themselves were read. Until Apple Health answers, the app goes by "
                                             "what it knew before, or by the usual time between your doses. Nothing you "
                                             "have was changed. Check Apple Health for new data again later.")}};
    emit problemChanged();
}

void AppModel::keepPieces()
{
    if (m_store.keepPieces(m_current, std::exchange(m_pieces, {}), m_piecesUntil))
        return;
    m_problem = {{QStringLiteral("title"), tr("Some details were not saved")},
                 {QStringLiteral("text"), tr("The daily figures are safe, but not the stretches of sleep and hours of steps "
                                             "behind them. Check that this device has free space, then check Apple "
                                             "Health for new data again.")}};
    emit problemChanged();
}

void AppModel::editData()
{
    if (!current())
        return;
    m_tidy.showSaved();
    m_dataList.startOver();
    setPage(QStringLiteral("data"));
}

bool AppModel::saveData()
{
    if (!current() || !m_tidy.hasChanges())
        return true;
    const auto project = m_tidy.finished();
    if (!project)
        return false;
    if (keep(*project))
        m_tidy.saved();
    return true;
}

bool AppModel::closeData()
{
    if (m_tidy.isImporting() || !saveData())
        return false;
    cancelTidy();
    return true;
}

QString AppModel::useData(const QStringList &ids)
{
    if (!current() || ids.isEmpty())
        return {};
    Project project = *current();
    for (const QString &id : ids) {
        if (const auto memory = m_store.readMemory(id.toStdString())) {
            if (!project.findMemory(memory->id))
                project.memories.push_back(*memory);
            continue;
        }
        const auto set = m_store.read(id.toStdString());
        if (!set || project.find(set->id))
            continue;
        const auto named = std::find_if(project.dataSets.begin(), project.dataSets.end(), [&](const DataSet &other) {
            return toQt(other.reading.name).compare(toQt(set->reading.name), Qt::CaseInsensitive) == 0;
        });
        if (named != project.dataSets.end())
            return tr("Two of them would be called %1, and you could not tell them apart. Choose one of them, or "
                      "change the name of the other one first, with Manage data in a project that has it.")
                .arg(toQt(named->reading.name));
        project.dataSets.push_back(*set);
    }
    if (const DataSet *main = project.mainMeasure())
        project.mainSet = main->id;
    const Project before = *current();
    if (!keep(project))
        return tr("This was not saved, and nothing has changed.");
    const bool asks = m_layerList.ask(tr("My data"), changedSets(before, project), {});
    setPage(asks ? QStringLiteral("choose") : QStringLiteral("chart"));
    return {};
}

void AppModel::leaveData(const QString &id)
{
    if (!m_tidy.isImporting())
        m_tidy.columns()->remove(id);
    if (m_page == QStringLiteral("data") && !hasData())
        setPage(QStringLiteral("import"));
}

void AppModel::setOnlyHere(const QString &id, bool only)
{
    if (!current())
        return;
    Project project = *current();
    for (DataSet &set : project.dataSets) {
        if (toQt(set.id) == id)
            set.onlyIn = only ? project.id : std::string();
    }
    keep(project);
}

void AppModel::shareWithAll(const QString &id)
{
    reportNotSaved(m_store.shareWithAll(id));
    allChanged();
}

void AppModel::bringBackMemory(const QString &id)
{
    reportNotSaved(m_store.bringBackMemory(id));
    allChanged();
}

void AppModel::askToDelete(const QString &id)
{
    m_deleting = id;
    emit deletingChanged();
}

void AppModel::keepData()
{
    askToDelete({});
}

QVariantMap AppModel::deleting() const
{
    const auto held = m_deleting.isEmpty() ? std::nullopt : m_store.held(m_deleting.toStdString());
    if (!held)
        return {};
    const QString used = MyDataModel::usedIn(*held);
    return {{QStringLiteral("name"), held->name},
            {QStringLiteral("records"), held->summary.records == 1 ? tr("its one entry")
                                            : tr("all %1 entries").arg(QLocale().toString(qlonglong(held->summary.records)))},
            {QStringLiteral("used"), used.isEmpty() ? tr("No project uses it now.") : tr("It goes away in %1.").arg(used)},
            {QStringLiteral("words"), tr("delete this data")}};
}

bool AppModel::isRightToDelete(const QString &typed) const
{
    const QString words = deleting()[QStringLiteral("words")].toString();
    return !words.isEmpty() && typed.simplified().compare(words, Qt::CaseInsensitive) == 0;
}

void AppModel::deleteData(const QString &typed)
{
    if (!isRightToDelete(typed))
        return;
    const QString id = m_deleting;
    const QString name = deleting()[QStringLiteral("name")].toString();
    keepData();
    QStringList left;
    const QString error = m_store.erase(id, &left);
    if (!error.isEmpty())
        return reportNotSaved(error);
    allChanged();
    leaveData(id);
    if (!left.isEmpty()) {
        m_problem = {{QStringLiteral("title"), tr("%1 was deleted, but a damaged file may still have it").arg(name)},
                     {QStringLiteral("text"), tr("The app could not take it out of these files. Delete them yourself if "
                                                 "you don't need them: %1").arg(left.join(u'\n'))}};
        emit problemChanged();
    }
}

void AppModel::takeOutOf(Project &project, const QStringList &ids)
{
    const auto isGone = [&ids](const std::string &id) { return ids.contains(toQt(id)); };
    project.dataSets.erase(std::remove_if(project.dataSets.begin(), project.dataSets.end(),
                                          [&](const DataSet &set) { return isGone(set.id); }), project.dataSets.end());
    project.layers.erase(std::remove_if(project.layers.begin(), project.layers.end(), [&](const ChartItem &item) {
        const auto *id = std::get_if<std::string>(&item);
        return id && isGone(*id);
    }), project.layers.end());
    if (isGone(project.mainSet)) {
        const DataSet *next = project.mainMeasure();
        project.mainSet = next ? next->id : std::string();
    }
}

void AppModel::takeOut(const QString &id)
{
    if (!current() || m_tidy.isImporting() || !current()->find(id.toStdString()))
        return;
    Project project = *current();
    takeOutOf(project, {id});
    if (keep(project))
        leaveData(id);
}

bool AppModel::keepSeveral(const Project &project, const QString &done)
{
    Project before = *current();
    if (!keep(project))
        return false;
    m_beforeSeveral = std::move(before);
    m_severalDone = done;
    emit severalChanged();
    m_tidy.showSaved();
    return true;
}

bool AppModel::changeSeveral(const QVariantMap &change)
{
    if (!current() || m_tidy.isImporting() || !saveData())
        return false;
    const QStringList ids = m_dataList.ticked();
    const QVariant byDose = change.value(QStringLiteral("byDose"));
    const QVariant combine = change.value(QStringLiteral("combine"));
    Project project = *current();
    int changed = 0;
    for (DataSet &set : project.dataSets) {
        if (!ids.contains(toQt(set.id)))
            continue;
        Reading &reading = set.reading;
        if (byDose.isValid() && reading.kind == Kind::Medication && courseOf(set.shown(), reading).doses.size() > 1) {
            reading.medication.byDose = byDose.toBool();
            ++changed;
        } else if (combine.isValid() && reading.canBeCharted() && !cameAsMedication(set)) {
            const auto ways = combineChoices(reading);
            const auto way = std::find(ways.begin(), ways.end(), Combine(combine.toInt()));
            if (way == ways.end())
                continue;
            reading.combine = *way;
            ++changed;
        }
    }
    return changed > 0 && keepSeveral(project, changed == 1 ? tr("1 changed.") : tr("%1 changed.").arg(changed));
}

bool AppModel::takeOutSeveral()
{
    if (!current() || m_tidy.isImporting() || !saveData())
        return false;
    const QStringList ids = m_dataList.ticked();
    Project project = *current();
    takeOutOf(project, ids);
    if (ids.isEmpty() || !keepSeveral(project, ids.size() == 1 ? tr("1 taken out.") : tr("%1 taken out.").arg(ids.size())))
        return false;
    if (!hasData())
        setPage(QStringLiteral("import"));
    return true;
}

void AppModel::undoSeveral()
{
    if (!m_beforeSeveral || !current() || m_beforeSeveral->id != current()->id || !saveData() || !m_beforeSeveral)
        return;
    const Project before = *m_beforeSeveral;
    if (keep(before))
        m_tidy.showSaved();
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
    if (logged && set != project.dataSets.end()) {
        // Together they are one, which has to be there for every project that uses either.
        const QString others = MyDataModel::usedIn(*m_store.held(logged->id), toQt(project.name));
        if (!set->onlyIn.empty() && !others.isEmpty())
            return tr("%1 is also used in %2, and this is only in this project. Let every project use this first, "
                      "or type a different name.").arg(toQt(logged->reading.name), others);
        if (set->onlyIn.empty() && !logged->onlyIn.empty())
            return tr("%1 is only in this project, and this is not. Let every project use it first, or type a "
                      "different name.").arg(toQt(logged->reading.name));
    }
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
    if (joined.empty() ? !keep(project) : !keepJoined(project, kept, joined))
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
    if (wasImporting)
        m_wizard.clear();
    m_tidy.cancel();
    setPage(!wasImporting && hasData() ? QStringLiteral("chart") : QStringLiteral("import"));
}

bool AppModel::finishTidy()
{
    auto project = m_tidy.finished();
    if (!project)
        return false;
    if (m_tidy.isImporting())
        m_wizard.putIn(*project);
    const Project before = *current();
    if (!keep(*project, m_tidy.isImporting() ? m_tidy.fileName() : QString()))
        return false;
    const bool imported = m_tidy.isImporting();
    const QString file = m_tidy.fileName();
    if (imported && m_tidy.fromHealth())
        keepPieces();
    const auto sets = changedSets(before, *project);
    const bool isGuided = m_wizard.isImporting();
    m_wizard.imported(int(sets.size()));
    m_tidy.stop();
    const bool asks = imported && m_layerList.ask(file, sets, m_tidy.goalLayer());
    if (asks && isGuided && m_layerList.allTicked())
        finishChoosing(); // no question, as the chart holds all of it
    if (m_layerList.isAsking() || !asks)
        setPage(asks ? QStringLiteral("choose") : QStringLiteral("chart"));
    return true;
}

void AppModel::showDraft()
{
    if (!m_isGuided) {
        m_wizard.clear();
        setPage(QStringLiteral("tidy"));
        return;
    }
    const bool asks = m_wizard.start();
    setPage(QStringLiteral("ask"));
    if (!asks && !finishTidy())
        showDetails(); // it says what has to change
}

void AppModel::nextQuestion()
{
    if (m_page != QStringLiteral("ask") || m_wizard.next())
        return;
    if (!m_wizard.isChanging()) {
        // What is wrong is about a column, and those are on the other screen.
        if (!finishTidy() && m_problem.isEmpty())
            showDetails();
        return;
    }
    Project project = *current();
    m_wizard.putIn(project);
    if (!keep(project))
        return;
    m_wizard.stopChanging(true);
    setPage(QStringLiteral("chart"));
}

void AppModel::skipQuestions()
{
    while (m_page == QStringLiteral("ask") && m_wizard.isReady()) {
        const QString step = m_wizard.step();
        nextQuestion();
        if (m_wizard.step() == step)
            return;
    }
}

void AppModel::previousQuestion()
{
    if (m_wizard.back())
        return;
    if (m_wizard.isChanging()) {
        m_wizard.stopChanging(false);
        setPage(QStringLiteral("chart"));
    } else {
        cancelTidy();
    }
}

void AppModel::changeAnswer(const QString &step)
{
    if (m_wizard.change(step))
        setPage(QStringLiteral("ask"));
}

void AppModel::showDetails()
{
    if (m_tidy.isImporting())
        setPage(QStringLiteral("tidy"));
}

void AppModel::showQuestions()
{
    if (m_tidy.isImporting() && m_wizard.isImporting() && !m_wizard.step().isEmpty())
        setPage(QStringLiteral("ask"));
}
