// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include "convert.h"
#include "text.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QTimeZone>
#include <QUuid>

#include <algorithm>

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
{
    theApp = this;
    int unreadable = 0;
    m_projects = m_store.loadAll(&unreadable);
    if (unreadable)
        m_notice = tr("%n project file(s) could not be opened, and were left as they are. A newer "
                      "version of the app may have made them. They are in %1.", nullptr, unreadable)
                       .arg(QDir::toNativeSeparators(folder));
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

bool AppModel::keep(const Project &project)
{
    const QString error = m_store.save(project);
    if (!error.isEmpty()) {
        m_problem = {{QStringLiteral("title"), tr("This was not saved")}, {QStringLiteral("text"), error}};
        emit problemChanged();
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

QString AppModel::createProject(const QString &name)
{
    const QString wanted = name.simplified();
    if (wanted.isEmpty())
        return tr("Type a name for the project, such as My mood.");
    for (const Project &project : m_projects) {
        if (toQt(project.name).compare(wanted, Qt::CaseInsensitive) == 0)
            return tr("You already have a project called %1. Type a different name.")
                .arg(toQt(project.name));
    }
    m_current.clear();
    if (keep({newId(), wanted.toStdString(), {}, now(), {}}))
        setPage(QStringLiteral("import"));
    return {};
}

void AppModel::openProject(const QString &id)
{
    m_current = id;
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
    emit projectsChanged();
    emit projectChanged();
}

void AppModel::openSample()
{
    const QString name = tr("Made-up example");
    QString emptied; // the example, if everything in it was deleted
    for (const Project &project : m_projects) {
        if (toQt(project.name) != name)
            continue;
        if (!project.dataSets.empty())
            return openProject(toQt(project.id));
        emptied = toQt(project.id);
    }
    FileError error;
    QFile file(QStringLiteral(":/samples/mood-and-sleep.csv"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto draft = readDraft(file.readAll(), error);
    Project project{newId(), name.toStdString(), {}, now(),
                    finished(draft, QFileInfo(file).fileName())};
    if (const DataSet *main = project.mainMeasure())
        project.mainSet = main->id;
    if (!emptied.isEmpty())
        project.id = emptied.toStdString();
    m_current = emptied;
    if (keep(project))
        setPage(QStringLiteral("chart"));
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
    const auto problems = m_draft->check();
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

void AppModel::showDraft()
{
    // A name the project already has gets a number, so the guess can be saved.
    QStringList used = takenNames();
    QList<ColumnsModel::Column> columns;
    for (size_t i = 0; i < m_draft->readings.size(); ++i) {
        ColumnsModel::Column column{toQt(newId()), m_draft->readings[i], m_draft->facts[i], {}, {},
                                    !m_draft->isDateOrTime(i)};
        if (column.shown) {
            const QString wanted = toQt(column.reading.name);
            QString name = wanted;
            for (int n = 2; used.contains(name, Qt::CaseInsensitive); ++n)
                name = wanted + u' ' + QString::number(n);
            column.reading.name = name.toStdString();
            used.append(name);
        }
        columns.append(column);
    }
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

QString AppModel::tidyText() const
{
    if (!m_draft)
        return tr("This is how the app reads your data. Your records are never changed, only how "
                  "they are read and shown.");
    return tr("The app looked at the %1 records in %2 and made a guess for each column. Correct "
              "anything it got wrong, or just carry on.")
        .arg(QLocale().toString(qulonglong(m_draft->rowCount())), m_fileName);
}

QStringList AppModel::dateColumns() const
{
    QStringList names;
    if (m_draft) {
        for (const std::string &name : m_draft->columnNames())
            names.append(toQt(name));
    }
    return names;
}

int AppModel::dateColumn() const
{
    return m_draft ? int(m_draft->dateColumn()) : -1;
}

void AppModel::setDateColumn(int column)
{
    if (!m_draft || column < 0 || size_t(column) == m_draft->dateColumn()
        || size_t(column) >= m_draft->columnNames().size())
        return;
    m_draft->setDateColumn(size_t(column));
    // What the user already chose for the other columns stays.
    auto columns = m_columns.columns();
    for (int i = 0; i < columns.size(); ++i)
        columns[i].shown = !m_draft->isDateOrTime(size_t(i));
    m_columns.setColumns(columns);
}

QString AppModel::dateText() const
{
    if (!m_draft)
        return {};
    if (m_draft->timeColumn() != ImportDraft::None)
        return tr("The time of day comes from %1.")
            .arg(toQt(m_draft->columnNames()[m_draft->timeColumn()]));
    return tr("A date without a time means the whole day.");
}

QStringList AppModel::dateOrders() const
{
    // Only asked when every date in the file could be read two ways.
    if (!m_draft || m_draft->exampleDate().empty())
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
    setTidyError({});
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
        if (column.shown)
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
    if (m_draft && !m_draft->dateOrder()) {
        setTidyError(tr("Choose how the dates are read. It is the first question on this page."));
        return false;
    }
    if (std::none_of(columns.cbegin(), columns.cend(), [](const ColumnsModel::Column &column) {
            return column.shown && column.reading.kind != Kind::LeaveOut;
        })) {
        setTidyError(tr("Everything is left out. Choose something else for at least one column."));
        return false;
    }
    if (!m_columns.validate(takenNames())) {
        setTidyError(tr("Something above needs correcting. It is marked in red."));
        return false;
    }

    Project project = *current();
    const QString main = mainKey();
    if (m_draft) {
        for (int i = 0; i < columns.size(); ++i)
            m_draft->readings[size_t(i)] = columns[i].reading;
        const auto problems = m_draft->check();
        if (!problems.empty()) {
            reject(*m_draft, problems);
            return false;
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
