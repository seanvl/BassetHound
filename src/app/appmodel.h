// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "columnsmodel.h"
#include "importer.h"
#include "projectlist.h"
#include "projectstore.h"
#include "series.h"
#include "weatherlookup.h"

#include <QObject>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QJSEngine;
class QQmlEngine;

// What the screens show and do. There is one, and QML calls it App.
class AppModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    // "projects", "import", "tidy" or "chart"
    Q_PROPERTY(QString page READ page NOTIFY pageChanged)
    Q_PROPERTY(ProjectList *list READ list CONSTANT)
    Q_PROPERTY(QVariantList projects READ projects NOTIFY projectsChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(QString projectName READ projectName NOTIFY projectChanged)
    Q_PROPERTY(bool hasData READ hasData NOTIFY projectChanged)

    Q_PROPERTY(ColumnsModel *columns READ columns CONSTANT)
    Q_PROPERTY(bool importing READ isImporting NOTIFY tidyChanged)
    // Everything in the file is in the project already.
    Q_PROPERTY(bool nothingNew READ nothingNew NOTIFY tidyChanged)
    Q_PROPERTY(QString tidyText READ tidyText NOTIFY tidyChanged)
    Q_PROPERTY(QVariantList dateColumns READ dateColumns NOTIFY tidyChanged)
    Q_PROPERTY(QVariantList otherColumns READ otherColumns NOTIFY tidyChanged)
    Q_PROPERTY(int dateColumn READ dateColumn WRITE setDateColumn NOTIFY tidyChanged)
    Q_PROPERTY(QString dateText READ dateText NOTIFY tidyChanged)
    Q_PROPERTY(QStringList dateOrders READ dateOrders NOTIFY tidyChanged)
    Q_PROPERTY(int dateOrder READ dateOrder WRITE setDateOrder NOTIFY tidyChanged)
    Q_PROPERTY(QString tidyError READ tidyError NOTIFY tidyChanged)
    Q_PROPERTY(QVariantList mainChoices READ mainChoices NOTIFY tidyChanged)
    Q_PROPERTY(QString mainKey READ mainKey WRITE setMainKey NOTIFY tidyChanged)

    Q_PROPERTY(QVariantMap problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QString measureName READ measureName NOTIFY measureChanged)
    // Everything that can be laid under the measure: key, name, hint, delay,
    // weather and shown.
    Q_PROPERTY(QVariantList layers READ layers NOTIFY measureChanged)
    Q_PROPERTY(QString cityName READ cityName NOTIFY measureChanged)
    Q_PROPERTY(bool weatherAllowed READ weatherAllowed NOTIFY measureChanged)
    // The rounded place that is sent to NASA, in words.
    Q_PROPERTY(QString weatherPlace READ weatherPlace NOTIFY measureChanged)
    Q_PROPERTY(bool weatherLoading READ weatherLoading NOTIFY weatherChanged)
    Q_PROPERTY(QString weatherError READ weatherError NOTIFY weatherChanged)
    Q_PROPERTY(int windowFlags READ windowFlags CONSTANT)

public:
    explicit AppModel(const QString &folder, QObject *parent = nullptr);
    ~AppModel() override;
    static AppModel *create(QQmlEngine *, QJSEngine *);

    QString page() const { return m_page; }
    ProjectList *list() { return &m_list; }
    QVariantList projects() const;
    QString notice() const { return m_notice; }
    QString projectName() const;
    bool hasData() const;
    ColumnsModel *columns() { return &m_columns; }
    bool isImporting() const { return bool(m_draft); }
    bool nothingNew() const;
    QString tidyText() const;
    // The columns that hold usable dates, as name, first values and how many are blank.
    QVariantList dateColumns() const;
    // A few of the other columns, to show next to the dates.
    QVariantList otherColumns() const;
    // The position in dateColumns() of the one in use, or -1 if the user still has
    // to choose.
    int dateColumn() const;
    void setDateColumn(int choice);
    QString dateText() const;
    QStringList dateOrders() const;
    int dateOrder() const;
    void setDateOrder(int order);
    QString tidyError() const { return m_tidyError; }
    QVariantList mainChoices() const;
    QString mainKey() const;
    void setMainKey(const QString &key);
    QVariantMap problem() const { return m_problem; }
    QString measureName() const;
    QVariantList layers() const;
    QString cityName() const;
    bool weatherAllowed() const;
    QString weatherPlace() const;
    bool weatherLoading() const { return m_lookup.isBusy(); }
    QString weatherError() const { return m_weatherError; }
    static int windowFlags();

    // The data set that the chart opens on, or null.
    const basset::DataSet *mainMeasure() const;
    // The last `days` days of it, or all of them if `days` is 0.
    basset::Series measureSeries(int days) const;
    // The layers on the chart, from top to bottom.
    std::vector<basset::Layer> shownLayers() const;
    // The figures of a layer from one day to another, in the units it is shown in.
    basset::DailyValues layerValues(basset::Layer layer, basset::Day from, basset::Day to) const;
    static QString layerName(basset::Layer layer);
    // When its figures arrive, for weather.
    static QString layerDelay(basset::Layer layer);
    // A figure with its unit, such as "8.5 h" or "41 \u00b0F".
    static QString layerText(basset::Layer layer, double value);
    static basset::Day today();
    // Where to look up weather instead of NASA, for tests.
    void setWeatherAddress(const QUrl &address) { m_lookup.setAddress(address); }

    // Creates a project, in a folder or at the top, and opens it. Returns what is
    // wrong with the name, if anything is.
    Q_INVOKABLE QString createProject(const QString &name, const QString &folder = {},
                                      const QString &description = {});
    Q_INVOKABLE QString editProject(const QString &id, const QString &name, const QString &description);
    Q_INVOKABLE void openProject(const QString &id);
    Q_INVOKABLE void deleteProject(const QString &id);
    Q_INVOKABLE void setFavorite(const QString &id, bool favorite);
    // What is in the folder moves up. No project is deleted.
    Q_INVOKABLE void deleteFolder(const QString &id);
    Q_INVOKABLE void openSample();
    Q_INVOKABLE void showProjects();
    Q_INVOKABLE void showImport();
    Q_INVOKABLE void showChart();

    // The largest cities that match what was typed, as name and where.
    Q_INVOKABLE QVariantList findCities(const QString &typed);
    // Moves the project to one of the cities found last.
    Q_INVOKABLE void chooseCity(int index);
    // Remembers that the user agreed to look up weather from NASA.
    Q_INVOKABLE void allowWeather();
    // Puts a layer on the chart. It needs a city, and weather needs the user's
    // agreement too; without them nothing happens.
    Q_INVOKABLE void addLayer(const QString &key);
    Q_INVOKABLE void removeLayer(const QString &key);
    // Whether the measure goes with a layer, in words and figures, over the last
    // `days` days. Empty when there is nothing to compare with yet.
    Q_INVOKABLE QVariantMap layerAnswer(const QString &key, int days) const;
    // Looks up the weather that the chart needs and does not have.
    Q_INVOKABLE void lookUpWeather();

    Q_INVOKABLE void importFile(const QUrl &file);
    Q_INVOKABLE void editData();
    // Deletes a saved data set at once, without saving what else was changed on the
    // "Your data" screen.
    Q_INVOKABLE void deleteDataSet(const QString &id);
    Q_INVOKABLE void cancelTidy();
    // Saves what is on the tidy-up screen. Returns false if something there or
    // in the file has to be corrected first.
    Q_INVOKABLE bool finishTidy();
    Q_INVOKABLE void adjustColumns();
    Q_INVOKABLE void closeProblem();

signals:
    void pageChanged();
    void projectsChanged();
    void noticeChanged();
    void projectChanged();
    void tidyChanged();
    void problemChanged();
    void measureChanged();
    void weatherChanged();

private:
    basset::Project *current();
    const basset::Project *current() const;
    QStringList takenNames() const;
    QString nameProblem(const QString &name, const QString &self) const;
    void setPage(const QString &page);
    void setNotice(const QString &notice);
    void setTidyError(const QString &error);
    void showDraft();
    // Compares the draft with what the project has.
    void findMatches();
    void putMatches(QList<ColumnsModel::Column> &columns) const;
    // The name of a column of the draft and what its first rows hold.
    QVariantMap preview(size_t column) const;
    // Whether a column of the draft gets a panel of its own.
    bool isData(size_t column) const;
    void reject(const QString &fileName, const QString &title, const QString &fix);
    void reject(const basset::ImportDraft &draft, const std::vector<basset::Problem> &problems);
    void reportNotSaved(const QString &error); // nothing to report if it is empty
    // Swaps in a changed project if it can be saved.
    bool keep(const basset::Project &project);

    void takeWeather(const WeatherLookup::Result &result);

    ProjectStore m_store;
    WeatherLookup m_lookup;
    QString m_weatherError;
    std::unique_ptr<basset::Cities> m_cities; // read when first needed
    std::vector<basset::City> m_foundCities;
    QList<basset::Project> m_projects;
    ProjectList m_list; // needs the two above
    QString m_current;
    QString m_page = QStringLiteral("projects");
    QString m_notice;
    ColumnsModel m_columns;
    std::unique_ptr<basset::ImportDraft> m_draft;
    std::vector<std::optional<basset::Match>> m_matches; // for each column of the draft
    QString m_fileName; // of the draft
    QString m_tidyError;
    QString m_mainKey;
    QVariantMap m_problem;
};
