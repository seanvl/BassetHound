// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "chartlayer.h"
#include "cities.h"
#include "chartlist.h"
#include "datalist.h"
#include "groupsmodel.h"
#include "chartsettings.h"
#include "checkmodel.h"
#include "healthreader.h"
#include "healthsaver.h"
#include "layerlist.h"
#include "entrylist.h"
#include "loglist.h"
#include "logmodel.h"
#include "memorymodel.h"
#include "mydatalist.h"
#include "picklist.h"
#include "mydatamodel.h"
#include "projectlist.h"
#include "projectstore.h"
#include "recipesmodel.h"
#include "series.h"
#include "tidymodel.h"
#include "weatherlookup.h"
#include "wizardmodel.h"
#include "yesnomodel.h"

#include <QObject>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <map>
#include <memory>

class QJSEngine;
class QQmlEngine;

// Which screen shows, the projects, and what is on the chart. There is one, and QML
// calls it App. The project list, the tidy-up screen and the list of what can go on
// the chart are models of their own.
class AppModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    // "projects", "mydata", "import", "ask", "tidy", "check", "choose", "chart", "log", "entries",
    // "memory" or "recipes"
    Q_PROPERTY(QString page READ page NOTIFY pageChanged)
    Q_PROPERTY(ProjectList *list READ list CONSTANT)
    Q_PROPERTY(QVariantList projects READ projects NOTIFY projectsChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    // Whether My data is damaged and there is a good copy to go on with.
    Q_PROPERTY(bool hasCopy READ hasCopy NOTIFY noticeChanged)
    // Everything the user has, whatever project uses it.
    Q_PROPERTY(MyDataModel *myData READ myData CONSTANT)
    Q_PROPERTY(MyDataList *myDataList READ myDataList CONSTANT)
    Q_PROPERTY(PickList *offerList READ offerList CONSTANT) // what My data has and this project does not
    // The data that the user was asked about before it is deleted: name, used and words. It
    // is empty when there is no question.
    Q_PROPERTY(QVariantMap deleting READ deleting NOTIFY deletingChanged)
    Q_PROPERTY(QString projectName READ projectName NOTIFY projectChanged)
    Q_PROPERTY(bool hasData READ hasData NOTIFY projectChanged)

    Q_PROPERTY(TidyModel *tidy READ tidy CONSTANT)
    // The questions about what is being imported.
    Q_PROPERTY(WizardModel *wizard READ wizard CONSTANT)
    Q_PROPERTY(LogModel *log READ log CONSTANT)
    Q_PROPERTY(LogList *logList READ logList CONSTANT)
    Q_PROPERTY(EntryList *entryList READ entryList CONSTANT)
    // What the user remembers and did not record. It is background, and never data.
    Q_PROPERTY(MemoryModel *memory READ memory CONSTANT)
    Q_PROPERTY(CheckModel *check READ check CONSTANT)
    // How a project reads the data of a source, and the files for that.
    Q_PROPERTY(RecipesModel *recipes READ recipes CONSTANT)
    Q_PROPERTY(YesNoModel *yesNo READ yesNo CONSTANT)
    // Whether the chart shows everything as yes or no.
    Q_PROPERTY(bool asYesNo READ asYesNo WRITE setAsYesNo NOTIFY measureChanged)
    // The user's own groups of moods, and whether the chart shows those.
    Q_PROPERTY(GroupsModel *groups READ groups CONSTANT)
    Q_PROPERTY(bool asGroups READ asGroups WRITE setAsGroups NOTIFY measureChanged)
    // What can go on the chart, for the user to choose from.
    Q_PROPERTY(LayerList *layerList READ layerList CONSTANT)
    Q_PROPERTY(ChartList *chartList READ chartList CONSTANT)
    Q_PROPERTY(DataList *dataList READ dataList CONSTANT)
    // What was just done to several data sets, in words, while it can be undone.
    Q_PROPERTY(QString severalDone READ severalDone NOTIFY severalChanged)
    // What the app calls that list. It is said in several places.
    Q_PROPERTY(QString layerListName READ layerListName CONSTANT)
    Q_PROPERTY(QVariantMap problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QString measureName READ measureName NOTIFY measureChanged)
    // What is on the chart under the measure: key, name, delay, weather and lookedUp.
    Q_PROPERTY(QVariantList layers READ layers NOTIFY measureChanged)
    // Whether the chart has a dot for each day of the measure, behind the line.
    Q_PROPERTY(bool showDots READ showDots WRITE setShowDots NOTIFY measureChanged)
    // How this device draws charts, in every project.
    Q_PROPERTY(ChartSettings *chartSettings READ chartSettings CONSTANT)
    Q_PROPERTY(QString cityName READ cityName NOTIFY measureChanged)
    Q_PROPERTY(bool weatherAllowed READ weatherAllowed NOTIFY measureChanged)
    // The rounded place that is sent to NASA, in words.
    Q_PROPERTY(QString weatherPlace READ weatherPlace NOTIFY measureChanged)
    Q_PROPERTY(bool weatherLoading READ weatherLoading NOTIFY weatherChanged)
    Q_PROPERTY(QString weatherError READ weatherError NOTIFY weatherChanged)
    // Whether this device has a health app to read from, and whether that is going on.
    // For saving what is logged here in the health app too.
    Q_PROPERTY(HealthSaver *healthSaver READ healthSaver CONSTANT)
    Q_PROPERTY(bool hasHealth READ hasHealth CONSTANT)
    Q_PROPERTY(bool healthLoading READ healthLoading NOTIFY healthChanged)
    Q_PROPERTY(int windowFlags READ windowFlags CONSTANT)

public:
    // Recipes are in a folder that the user can reach. Without one, it is next to My data.
    explicit AppModel(const QString &folder, const QString &recipes = {}, QObject *parent = nullptr);
    ~AppModel() override;
    static AppModel *create(QQmlEngine *, QJSEngine *);

    QString page() const { return m_page; }
    ProjectList *list() { return &m_list; }
    QVariantList projects() const;
    QString notice() const { return m_notice; }
    bool hasCopy() const { return m_store.copyToUse().isValid(); }
    MyDataModel *myData() { return &m_myData; }
    MyDataList *myDataList() { return &m_myDataList; }
    PickList *offerList() { return &m_offerList; }
    QVariantMap deleting() const;
    QString projectName() const;
    bool hasData() const;
    TidyModel *tidy() { return &m_tidy; }
    WizardModel *wizard() { return &m_wizard; }
    LogModel *log() { return &m_log; }
    LogList *logList() { return &m_logList; }
    EntryList *entryList() { return &m_entryList; }
    MemoryModel *memory() { return &m_memory; }
    CheckModel *check() { return &m_check; }
    RecipesModel *recipes() { return &m_recipes; }
    YesNoModel *yesNo() { return &m_yesNo; }
    bool asYesNo() const;
    void setAsYesNo(bool yesNo); // saved with the project
    GroupsModel *groups() { return &m_groups; }
    bool asGroups() const;
    void setAsGroups(bool groups); // saved with the project; needs groups first
    LayerList *layerList() { return &m_layerList; }
    ChartList *chartList() { return &m_chartList; }
    DataList *dataList() { return &m_dataList; }
    QString severalDone() const { return m_severalDone; }
    static QString layerListName() { return tr("Show on chart"); }
    QVariantMap problem() const { return m_problem; }
    QString measureName() const;
    QVariantList layers() const;
    bool showDots() const;
    void setShowDots(bool show); // saved with the project
    ChartSettings *chartSettings() { return &m_chartSettings; }
    QString cityName() const;
    bool weatherAllowed() const;
    QString weatherPlace() const;
    bool weatherLoading() const { return m_lookup.isBusy(); }
    QString weatherError() const { return m_weatherError; }
    HealthSaver *healthSaver() { return &m_healthSaver; }
    bool hasHealth() const { return bool(m_health); }
    bool healthLoading() const { return !m_healthProject.isEmpty(); }
    static int windowFlags();

    // The data set that the chart opens on, or null.
    const basset::DataSet *mainMeasure() const;
    // How the chart reads it now. Over time that is its own scale, also when it is
    // shown as yes or no in the other view. As groups, it is moods.
    basset::Reading measureReading() const;
    basset::DailyValues measureDays() const; // the figures that go with it
    // The last `days` days of it, or all of them if `days` is 0.
    basset::Series measureSeries(int days) const;
    // The layers on the chart, from top to bottom.
    std::vector<basset::ChartItem> shownLayers() const;
    // One of them, with its figures from one day to another.
    std::optional<ChartLayer> layer(const basset::ChartItem &item, basset::Day from, basset::Day to) const;
    static basset::Day today();
    // Where to look up weather instead of NASA, for tests.
    void setWeatherAddress(const QUrl &address) { m_lookup.setAddress(address); }

    // Reads from this instead of the device's own health app, for tests. Call it before
    // the screens load.
    void setHealth(std::unique_ptr<HealthReader> reader);

    // Creates a project, in a folder or at the top, and opens it. Returns what is
    // wrong with the name, if anything is.
    Q_INVOKABLE QString createProject(const QString &name, const QString &folder = {},
                                      const QString &description = {});
    Q_INVOKABLE QString editProject(const QString &id, const QString &name, const QString &description);
    Q_INVOKABLE void openProject(const QString &id);
    // It can come back for 30 days, and its data stays in My data.
    Q_INVOKABLE void deleteProject(const QString &id);
    Q_INVOKABLE void bringBackProject(const QString &id);
    // Goes on with the last good copy when My data is damaged.
    Q_INVOKABLE void useCopy();
    Q_INVOKABLE void showMyData();
    Q_INVOKABLE void setFavorite(const QString &id, bool favorite);
    // What is in the folder moves up. No project is deleted.
    Q_INVOKABLE void deleteFolder(const QString &id);
    Q_INVOKABLE void openSample();
    Q_INVOKABLE void showProjects();
    Q_INVOKABLE void showImport();
    Q_INVOKABLE void showChart();
    Q_INVOKABLE void showLog();
    // The entries of a data set, for correcting them.
    Q_INVOKABLE void showEntries(const QString &id);
    // For adding an entry to that data set, from its list of entries.
    Q_INVOKABLE void logInto(const QString &id);
    // From the entries back to the screen for managing data.
    Q_INVOKABLE void backToData();

    // The largest cities that match what was typed, as name and where.
    Q_INVOKABLE QVariantList findCities(const QString &typed);
    // Moves the project to one of the cities found last.
    Q_INVOKABLE void chooseCity(int index);
    // Remembers that the user agreed to look up weather from NASA.
    Q_INVOKABLE void allowWeather();
    // Puts a layer on the chart. Daylight and weather need a city, and weather needs the
    // user's agreement too; without them nothing happens. It goes right below the measure,
    // and when the chart is full, the lowest one comes off.
    Q_INVOKABLE void addLayer(const QString &key);
    Q_INVOKABLE void removeLayer(const QString &key);
    // Whether the measure goes with a layer, in words and figures, over the last
    // `days` days. Empty when there is nothing to compare with yet.
    Q_INVOKABLE QVariantMap layerAnswer(const QString &key, int days) const;
    // How a medication is shown: each dose apart or all together, and what its days without
    // a record were, as in basset::Unmarked. Its records stay as they are.
    Q_INVOKABLE void setByDose(const QString &key, bool byDose);
    Q_INVOKABLE void setUnmarked(const QString &key, int unmarked);
    // How many hours after a dose a mood still goes with it, and the hour when a dose is no
    // morning dose any more.
    Q_INVOKABLE void setHoursAfterDose(const QString &key, int hours);
    Q_INVOKABLE void setMorningUntil(const QString &key, int hour);
    // Looks up the weather that the chart needs and does not have.
    Q_INVOKABLE void lookUpWeather();

    Q_INVOKABLE void importFile(const QUrl &file);
    // Gives the open project a recipe of its own, as the text of its file. Returns the mistakes
    // in it. With any, nothing changes.
    QStringList useRecipe(const QByteArray &text);
    Q_INVOKABLE void showRecipes();
    Q_INVOKABLE void leaveRecipes(); // back to the screen for managing data
    // Asks for permission to read these from the health app, and then imports them.
    Q_INVOKABLE void importHealth(bool mood, bool sleep, bool steps, bool medications = false);
    // Looks for what is new in the health app, for what the project already has from there.
    Q_INVOKABLE void checkHealth();
    Q_INVOKABLE void finishCheck(); // saves what is on that screen
    Q_INVOKABLE void editData();
    // Saves what was changed on the screen for managing data, and stays there. Returns false if
    // something has to be corrected first. A file that can't be written is reported, and then
    // the change is tried again with the next one.
    Q_INVOKABLE bool saveData();
    // For those that are ticked in the list: `byDose` for the medications with more than one dose
    // and `combine` for the measures. What is not in `change` stays as it is. All of it is saved
    // at once, or nothing is. Returns false then, and the app says so.
    Q_INVOKABLE bool changeSeveral(const QVariantMap &change);
    Q_INVOKABLE bool takeOutSeveral();
    Q_INVOKABLE void undoSeveral(); // until something else is changed
    // Like saveData(), and goes back to the chart.
    Q_INVOKABLE bool closeData();
    // Adds data sets from My data to the project. Returns what is wrong, or nothing.
    Q_INVOKABLE QString useData(const QStringList &ids);
    // Takes a data set out of this project at once, without saving what else was changed on
    // the screen for managing data. It stays in My data.
    Q_INVOKABLE void takeOut(const QString &id);
    // Whether only this project may use it. No other project can use it at that time.
    Q_INVOKABLE void setOnlyHere(const QString &id, bool only);
    Q_INVOKABLE void shareWithAll(const QString &id);
    // Brings back something from memory that was deleted, in every project that had it.
    Q_INVOKABLE void bringBackMemory(const QString &id);
    // Deleting data is for good, in every project. The user has to type `words` first.
    Q_INVOKABLE void askToDelete(const QString &id);
    Q_INVOKABLE void keepData(); // the answer is no
    Q_INVOKABLE bool isRightToDelete(const QString &typed) const;
    Q_INVOKABLE void deleteData(const QString &typed);
    // What is logged by hand under that name, if it can be joined with the data set `id`: text.
    Q_INVOKABLE QVariantMap sameName(const QString &id, const QString &name) const;
    // Counts the doses of what is no medication, under a name of its own. `together` is 1 to
    // join it with what sameName() found, 0 to keep that apart, and -1 without an answer.
    // Saves at once. Returns what is wrong, or nothing.
    Q_INVOKABLE QString countDoses(const QString &id, const QString &name, int together);
    Q_INVOKABLE void makeMedication(const QString &id);
    Q_INVOKABLE void cancelTidy();
    // Whether an import asks its questions one at a time. Without that, it goes to the screen with
    // every detail, which the questions have a link to.
    void setGuided(bool guided) { m_isGuided = guided; }
    // Takes the answer on the screen. After the last one, this finishes the import.
    Q_INVOKABLE void nextQuestion();
    // Takes the usual answer for the rest, up to a question that has none.
    Q_INVOKABLE void skipQuestions();
    // Before the first question, this goes back to where the user came from.
    Q_INVOKABLE void previousQuestion();
    Q_INVOKABLE void changeAnswer(const QString &step);
    Q_INVOKABLE void showDetails();
    Q_INVOKABLE void showQuestions(); // back from there
    // Saves what is on the tidy-up screen. Returns false if something there or
    // in the file has to be corrected first. After an import that brought something new,
    // the next screen asks what to put on the chart.
    Q_INVOKABLE bool finishTidy();
    // Puts what was ticked on the chart, and shows it.
    Q_INVOKABLE void finishChoosing();
    Q_INVOKABLE void adjustColumns();
    Q_INVOKABLE void closeProblem();

signals:
    void severalChanged();
    void pageChanged();
    void projectsChanged();
    void noticeChanged();
    void deletingChanged();
    void projectChanged();
    void problemChanged();
    void measureChanged();
    void weatherChanged();
    void healthChanged();

private:
    const basset::Project *current() const;
    QString nameProblem(const QString &name, const QString &self) const;
    void setPage(const QString &page);
    void setNotice(const QString &notice);
    void keepPieces(); // of what Health gave last
    void reportNotSaved(const QString &error); // nothing to report if it is empty
    // Swaps in a changed project if it can be saved. New records came from `imported`,
    // if they did not come from the user.
    bool keep(const basset::Project &project, const QString &imported = {});
    bool keepJoined(const basset::Project &project, const std::string &kept, const std::string &joined);
    void allChanged(); // tells the screens
    // After data went away: takes it off the screen for managing data.
    void leaveData(const QString &id);
    bool keepSeveral(const basset::Project &project, const QString &done);
    static void takeOutOf(basset::Project &project, const QStringList &ids);
    void setView(basset::View view);
    // The first and last day on the chart. Nothing where days are not in order of date.
    std::optional<basset::DayRange> shownDays(int days) const;

    void changeMedication(const QString &key, const std::function<void(basset::MedicationChoices &)> &change);
    // Whether it can go on the chart right now.
    bool mayShow(const basset::ChartItem &item) const;
    void takeWeather(const WeatherLookup::Result &result);
    void showDraft(); // what was just read for an import
    void readHealth(HealthReader::Kinds kinds);
    void reportNoPlans();
    void takeHealth(const basset::HealthRecords &records, const QString &error);

    ProjectStore m_store;
    WeatherLookup m_lookup;
    QString m_weatherError;
    std::unique_ptr<HealthReader> m_health; // null without a health app
    QString m_healthProject; // the id it is reading for, or empty
    QString m_healthPage; // where the user asked for it
    // What was read, until the import is saved.
    std::map<std::string, std::vector<basset::Piece>> m_pieces;
    basset::Day m_piecesUntil;
    bool m_isCheck = false; // whether it is only about what is new
    std::unique_ptr<basset::Cities> m_cities; // read when first needed
    std::vector<basset::City> m_foundCities;
    ProjectList m_list; // needs m_store
    HealthSaver m_healthSaver; // needs m_store and m_list
    std::set<std::string> m_healthHad; // what this app had saved there when reading began
    MyDataModel m_myData; // needs m_store
    MyDataList m_myDataList; // needs m_myData
    PickList m_offerList; // this too
    QString m_deleting; // the id of a data set
    QString m_current;
    QString m_page = QStringLiteral("projects");
    QString m_notice;
    TidyModel m_tidy; // needs m_store
    ChartSettings m_chartSettings;
    LayerList m_layerList;
    ChartList m_chartList; // needs m_layerList
    LogModel m_log;
    LogList m_logList; // needs m_log
    EntryList m_entryList; // this too
    MemoryModel m_memory; // needs m_store
    std::optional<basset::Project> m_beforeSeveral;
    QString m_severalDone;
    DataList m_dataList; // needs m_tidy and m_memory
    CheckModel m_check;
    YesNoModel m_yesNo;
    GroupsModel m_groups;
    WizardModel m_wizard; // needs m_tidy and m_groups
    bool m_isGuided = false;
    RecipesModel m_recipes; // needs m_store
    QVariantMap m_problem;
};
