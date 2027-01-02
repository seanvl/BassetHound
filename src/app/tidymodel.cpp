// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "tidymodel.h"

#include "convert.h"
#include "entries.h"
#include "importfile.h"
#include "importtext.h"
#include "medication.h"
#include "recipes.h"
#include "text.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>

#include <algorithm>
#include <set>

using namespace basset;

static constexpr qint64 SizeLimit = 100 * 1024 * 1024;

TidyModel::TidyModel(const ProjectStore &store, std::function<const Project *()> project, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_project(std::move(project))
{
    connect(&m_columns, &ColumnsModel::edited, this, [this] {
        m_error.clear();
        emit changed();
    });
}

bool TidyModel::read(const QUrl &url)
{
    // On a phone, the address can be something only QFile understands.
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    const QString name = QFileInfo(url.path()).fileName();
    m_draft.reset();
    if (!m_project())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        reject(name, tr("The app could not open this file (%1)").arg(file.errorString()),
               tr("Check that the file is still there and that you are allowed to open it, "
                  "then choose it again."));
        return false;
    }
    if (file.size() > SizeLimit) {
        reject(name, tr("This file is larger than 100 MB"),
               tr("Split it into smaller files, and import them one at a time."));
        return false;
    }

    // Part of a file could look like all of it.
    const qint64 size = file.size();
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError || bytes.size() < size) {
        reject(name, tr("The app could not read all of this file (%1)").arg(file.errorString()),
               tr("If it is in a cloud folder, wait until it is on this device. Then choose it again."));
        return false;
    }

    FileError error;
    ImportDraft draft = readDraft(bytes, error);
    m_fromHealth = false;
    return take(name, std::move(draft), error);
}

bool TidyModel::read(const HealthRecords &records, const QString &problem)
{
    const QString name = tr("Apple Health");
    m_draft.reset();
    if (!m_project())
        return false;
    if (!problem.isEmpty()) {
        reject(name, problem, tr("Unlock your device if it is locked, then try again."));
        return false;
    }
    FileError error;
    ImportDraft draft = readHealth(records, healthRecipe(), error);
    m_fromHealth = true;
    if (!take(name, std::move(draft), error))
        return false;
    // A mood is what most people want to look into, also as a yes or no.
    for (const auto &column : m_columns.columns()) {
        if (m_mainKey.isEmpty() && !m_project()->mainMeasure() && column.shown && column.reading.isAboutMood())
            setMainKey(column.key);
    }
    return true;
}

bool TidyModel::take(const QString &name, ImportDraft draft, const FileError &error)
{
    if (!error.title.empty()) {
        reject(name, toQt(error.title), toQt(error.fix));
        return false;
    }
    m_fileName = name;
    m_draft = std::make_unique<ImportDraft>(std::move(draft));
    m_others.clear();
    for (const ProjectStore::Held &held : m_store.heldFor(*m_project())) {
        if (auto set = m_store.read(held.id.toStdString()))
            m_others.push_back(std::move(*set));
    }
    findMatches();
    // What the user chose for the same data before is a better guess than a new one.
    for (size_t i = 0; i < m_matches.size(); ++i) {
        if (!m_matches[i] || !m_matches[i]->overlap.fits)
            continue;
        Reading reading = matched(i).reading;
        if (reading.kind == Kind::LeaveOut)
            continue;
        reading.name = m_draft->readings[i].name;
        if (const auto it = m_draft->plans.find(i); it != m_draft->plans.end())
            update(reading.medication.plan, it->second, m_draft->plansKnown);
        m_draft->readings[i] = reading;
    }
    auto problems = m_draft->check();
    // Problems with the dates can wait until it is clear which column holds them.
    if (!m_draft->dateColumnIsKnown()) {
        problems.erase(std::remove_if(problems.begin(), problems.end(),
                                      [](const Problem &problem) { return problem.aboutValue; }),
                       problems.end());
    }
    if (!problems.empty()) {
        reject(problems);
        return false;
    }
    showDraft();
    return true;
}

ColumnsModel::Column TidyModel::columnFor(const DataSet &set)
{
    std::vector<std::string_view> values;
    values.reserve(set.records.size());
    for (const Record &record : set.records)
        values.push_back(record.text);
    ColumnsModel::Column column{toQt(set.id), set.reading, lookAt(values, set.reading), {}, {}, true};
    column.doses = dosesIn(set.records, column);
    column.wasMedication = cameAsMedication(set);
    std::set<Day> days;
    for (const Record &record : set.records)
        days.insert(record.when.day);
    if (!days.empty())
        column.emptyDays = days.rbegin()->number() - days.begin()->number() + 1 - int(days.size());
    return column;
}

void TidyModel::saved()
{
    m_columns.setTouched(false);
    setError({});
}

void TidyModel::showAgain(const DataSet &set)
{
    m_columns.replace(columnFor(set));
}

void TidyModel::showSaved()
{
    const Project *project = m_project();
    if (!project)
        return;
    m_draft.reset();
    QList<ColumnsModel::Column> columns;
    for (const DataSet &set : project->dataSets)
        columns.append(columnFor(set));
    m_mainKey = toQt(project->mainSet);
    m_goal.clear();
    m_columns.setColumns(columns);
}

void TidyModel::showDraft()
{
    // A name the project already has gets a number, so the guess can be saved.
    QStringList used = takenNames();
    QList<ColumnsModel::Column> columns;
    for (size_t i = 0; i < m_draft->readings.size(); ++i) {
        ColumnsModel::Column column{toQt(newId()), m_draft->readings[i], m_draft->facts[i], {}, {},
                                    isData(i)};
        if (fromHealth() && column.shown)
            column.about = aboutHealth(i);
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
    m_goal.clear();
    m_columns.setColumns(columns);
}

// What the chart opened on before stays on it, in the place of what it opens on now.
static void openOn(Project &project, const std::string &main)
{
    const DataSet *before = project.mainMeasure();
    const ChartItem old = before ? before->id : std::string();
    const bool isOther = before && before->id != main;
    project.mainSet = main;
    if (!isOther || !project.canShow(old) || project.shows(old))
        return;
    const auto place = std::find(project.layers.begin(), project.layers.end(), ChartItem(main));
    if (place == project.layers.end())
        project.layers.insert(project.layers.begin(), old);
    else
        *place = old;
}

std::optional<Project> TidyModel::finished()
{
    if (!m_project())
        return std::nullopt;
    const auto &columns = m_columns.columns();
    if (m_draft && !m_draft->dateColumnIsKnown()) {
        setError(tr("Choose which column holds the dates. It is the first question on this page."));
        return std::nullopt;
    }
    if (m_draft && !m_draft->dateOrder()) {
        setError(tr("Choose how the dates are read. It is the first question on this page."));
        return std::nullopt;
    }
    if (!repeats().isEmpty() && repeatsCount() < 0) {
        setError(tr("Say whether the same amount twice is one or two. It is the question near the top of this page."));
        return std::nullopt;
    }
    if (std::none_of(columns.cbegin(), columns.cend(), [](const ColumnsModel::Column &column) {
            return column.shown && (column.isJoined() || column.reading.kind != Kind::LeaveOut);
        })) {
        setError(tr("Everything is left out. Choose something else for at least one column."));
        return std::nullopt;
    }
    if (std::any_of(columns.cbegin(), columns.cend(), [](const ColumnsModel::Column &column) {
            return column.shown && column.isJoined() && column.join == Join::Ask;
        })) {
        setError(tr("Some new values differ from the ones that are there. Choose which to "
                    "keep, below."));
        return std::nullopt;
    }
    if (!m_columns.validate(takenNames())) {
        setError(tr("Something below needs correcting. It is marked in red."));
        return std::nullopt;
    }

    m_goalLayer.clear();
    m_savedKeys.clear();
    const QString about = m_goal.section(u':', 0, 0) == QStringLiteral("dose") || m_goal.section(u':', 0, 0) == QStringLiteral("skip")
        ? m_goal.section(u':', 1) : QString();
    Project project = *m_project();
    const QString main = mainKey();
    if (m_draft) {
        const auto isAdded = [&columns](size_t i) {
            return columns[int(i)].shown && columns[int(i)].isJoined();
        };
        // What is in My data, and not in this project yet, comes into it.
        std::vector<size_t> places(m_draft->readings.size());
        for (size_t i = 0; i < places.size(); ++i) {
            if (!isAdded(i))
                continue;
            places[i] = isElsewhere(i) ? project.dataSets.size() : m_matches[i]->set;
            if (isElsewhere(i))
                project.dataSets.push_back(matched(i));
        }
        for (size_t i = 0; i < m_draft->readings.size(); ++i) {
            m_draft->readings[i] = columns[int(i)].reading;
            if (!isAdded(i))
                continue;
            if (m_matches[i]->overlap.nothingNew())
                m_draft->readings[i].kind = Kind::LeaveOut;
            else
                m_draft->readings[i] = project.dataSets[places[i]].reading;
        }
        const auto problems = m_draft->check();
        if (!problems.empty()) {
            reject(problems);
            return std::nullopt;
        }
        for (size_t i = 0; i < m_draft->readings.size(); ++i) {
            if (!isAdded(i))
                continue;
            DataSet &set = project.dataSets[places[i]];
            // From now on it has a source, next to what was logged here before.
            if (set.source.empty() && m_matches[i]->overlap.added > 0) {
                for (Record &record : set.records)
                    record.here = true;
                set.source = m_fileName.toStdString();
                set.column = m_draft->columnNames()[i];
            }
            addTo(set, m_draft->records(i, set.reading), columns[int(i)].reading, columns[int(i)].join);
            if (const auto it = m_draft->aboutDay.find(i); it != m_draft->aboutDay.end())
                addAboutDay(set, it->second);
            if (const auto it = m_draft->plans.find(i); it != m_draft->plans.end())
                update(set.reading.medication.plan, it->second, m_draft->plansKnown);
            m_savedKeys.insert(columns[int(i)].key, toQt(set.id));
            if (columns[int(i)].key == about)
                m_goalLayer = toQt(itemKey(set.id));
            m_draft->readings[i].kind = Kind::LeaveOut; // so it is not a new data set too
        }
        const std::vector<DataSet> added = newDataSets(*m_draft, m_fileName);
        project.dataSets.insert(project.dataSets.end(), added.begin(), added.end());
        project.mainSet = main.toStdString();
        // The choice of main measure was made before the new data sets had ids.
        for (const auto &column : columns) {
            for (const DataSet &set : added) {
                if (column.shown && set.reading.name == column.reading.name)
                    m_savedKeys.insert(column.key, toQt(set.id));
                if (column.key == main && set.reading.name == column.reading.name)
                    project.mainSet = set.id;
                if (column.key == about && set.reading.name == column.reading.name)
                    m_goalLayer = toQt(itemKey(set.id));
            }
        }
    } else {
        for (int i = 0; i < columns.size(); ++i) {
            Reading &reading = project.dataSets[size_t(i)].reading;
            // The chart opens the way that was just chosen for it.
            if (columns[i].key == main && reading.asYesNo != columns[i].reading.asYesNo && project.view != View::Groups)
                project.view.reset();
            reading = columns[i].reading;
        }
        openOn(project, main.toStdString());
    }
    return project;
}

std::optional<DataSet> TidyModel::newMood(const QString &key) const
{
    if (!m_draft || !m_draft->dateColumnIsKnown() || !m_draft->dateOrder() || !m_project())
        return std::nullopt;
    const auto &columns = m_columns.columns();
    for (int i = 0; i < columns.size(); ++i) {
        const auto &column = columns[i];
        const auto place = size_t(i);
        const bool isHeld = column.shown && column.isJoined() && isElsewhere(place);
        const bool isNew = column.shown && !column.isJoined() && column.reading.kind != Kind::LeaveOut;
        if (!(isHeld && toQt(matched(place).id) == key) && !(isNew && column.key == key))
            continue;
        DataSet set;
        if (isHeld)
            set = matched(place);
        else
            set.reading = column.reading;
        if (!set.reading.isAboutMood())
            return std::nullopt;
        set.column = m_draft->columnNames()[place];
        const auto records = m_draft->records(place, set.reading);
        if (isHeld)
            addTo(set, records, column.reading, column.join == Join::Ask ? Join::KeepOld : column.join);
        else
            set.records = records;
        if (const auto it = m_draft->aboutDay.find(place); it != m_draft->aboutDay.end())
            addAboutDay(set, it->second);
        return set;
    }
    return std::nullopt;
}

QList<int> TidyModel::changedRows() const
{
    QList<int> rows;
    int row = 0;
    for (const auto &column : m_columns.columns()) {
        if (!column.shown)
            continue;
        if (column.reading.kind != Kind::LeaveOut && column.match[QStringLiteral("changed")].toInt() > 0)
            rows.append(row);
        ++row;
    }
    return rows;
}

void TidyModel::stop()
{
    m_draft.reset();
    m_others.clear();
    m_matches.clear();
}

void TidyModel::cancel()
{
    stop();
    setError({});
}

bool TidyModel::nothingNew() const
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

QString TidyModel::text() const
{
    if (!m_draft)
        return tr("This is how the app reads your data. Your records are never changed, only how "
                  "they are read and shown.");
    if (fromHealth() && !nothingNew())
        return tr("This is what Apple Health has for you. All of it is kept, and you choose what goes on the chart.");
    if (nothingNew())
        return tr("Everything in %1 is in this project, so there is nothing to add.").arg(m_fileName);
    return tr("The app looked at the %1 records in %2 and made a guess for each column. Correct "
              "anything it got wrong, or just carry on.")
        .arg(QLocale().toString(qulonglong(m_draft->rowCount())), m_fileName);
}

QVariantList TidyModel::dateColumns() const
{
    QVariantList choices;
    if (m_draft) {
        for (const size_t column : m_draft->dateColumns())
            choices.append(preview(column));
    }
    return choices;
}

QVariantList TidyModel::otherColumns() const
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

int TidyModel::dateColumn() const
{
    if (!m_draft || !m_draft->dateColumnIsKnown())
        return -1;
    const auto &choices = m_draft->dateColumns();
    return int(std::find(choices.begin(), choices.end(), m_draft->dateColumn()) - choices.begin());
}

void TidyModel::setDateColumn(int choice)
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

QString TidyModel::dateText() const
{
    if (!m_draft || !m_draft->dateColumnIsKnown())
        return {};
    const QString dates = toQt(m_draft->columnNames()[m_draft->dateColumn()]);
    if (m_draft->timeColumn() != ImportDraft::None)
        return tr("The date comes from the %1 column, and the time of day from %2.")
            .arg(dates, toQt(m_draft->columnNames()[m_draft->timeColumn()]));
    return tr("The date comes from the %1 column. A date without a time means the whole day.").arg(dates);
}

QStringList TidyModel::dateOrders() const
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

int TidyModel::dateOrder() const
{
    return m_draft && m_draft->dateOrder() ? int(*m_draft->dateOrder()) : -1;
}

void TidyModel::setDateOrder(int order)
{
    if (!m_draft || order < 0 || order > 1)
        return;
    m_draft->setDateOrder(DateOrder(order));
    findMatches();
    auto columns = m_columns.columns();
    putMatches(columns);
    m_columns.setColumns(columns);
}

QString TidyModel::repeats() const
{
    if (!m_draft)
        return {};
    const auto &columns = m_columns.columns();
    for (int i = 0; i < columns.size(); ++i) {
        const auto &column = columns[i];
        if (!column.shown || column.repeat.isEmpty() || (column.isJoined() && !column.repeatIsNew))
            continue;
        const Reading &reading = column.isJoined() ? matched(size_t(i)).reading : column.reading;
        // It only makes a difference for amounts that add up.
        if (reading.kind == Kind::Number && combineOf(reading) == Combine::Total)
            return tr("%1 has the same amount more than once at the same time, such as %2. Are those separate, "
                      "or is it the same one twice?").arg(toQt(reading.name), column.repeat);
    }
    return {};
}

int TidyModel::repeatsCount() const
{
    return m_draft && m_draft->repeatsCount ? int(*m_draft->repeatsCount) : -1;
}

void TidyModel::setRepeatsCount(int count)
{
    if (!m_draft || count < 0 || count > 1)
        return;
    m_draft->repeatsCount = count == 1;
    findMatches();
    auto columns = m_columns.columns();
    putMatches(columns);
    m_columns.setColumns(columns);
}

QVariantList TidyModel::mainChoices() const
{
    QVariantList choices;
    const Project *project = m_project();
    const DataSet *main = project ? project->mainMeasure() : nullptr;
    // Most people would never open the chart on a medication or a word, so those are only
    // among them once they were chosen.
    const auto isChosen = [&](const QString &key) { return key == m_mainKey || (main && key == toQt(main->id)); };
    const auto add = [&](const QString &key, const Reading &reading) {
        if (reading.canBeMain() || (reading.canBeChosen() && isChosen(key)))
            choices.append(QVariantMap{{QStringLiteral("key"), key}, {QStringLiteral("name"), toQt(reading.name)},
                                       {QStringLiteral("rank"), reading.mainRank()}});
    };
    if (project && m_draft) {
        for (const DataSet &set : project->dataSets)
            add(toQt(set.id), set.reading);
    }
    const auto &columns = m_columns.columns();
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].shown && !columns[i].isJoined())
            add(columns[i].key, columns[i].reading);
        else if (columns[i].shown && m_draft && isElsewhere(size_t(i)))
            add(toQt(matched(size_t(i)).id), matched(size_t(i)).reading);
    }
    return choices;
}

static bool isMood(const QString &name)
{
    return name.compare(QStringLiteral("mood"), Qt::CaseInsensitive) == 0;
}

QString TidyModel::mainKey() const
{
    const QVariantList choices = mainChoices();
    const Project *project = m_project();
    const DataSet *saved = project ? project->mainMeasure() : nullptr;
    for (const QString &wanted : {m_mainKey, saved ? toQt(saved->id) : QString()}) {
        for (const QVariant &choice : choices) {
            if (choice.toMap()[QStringLiteral("key")] == wanted)
                return wanted;
        }
    }
    const auto rank = [](const QVariant &choice) { return choice.toMap()[QStringLiteral("rank")].toInt(); };
    const auto first = std::min_element(choices.begin(), choices.end(),
                                        [&](const QVariant &a, const QVariant &b) { return rank(a) < rank(b); });
    return first == choices.end() ? QString() : first->toMap()[QStringLiteral("key")].toString();
}

void TidyModel::setMainKey(const QString &key)
{
    m_mainKey = key;
    m_columns.setTouched(true);
    emit changed();
}

QVariantList TidyModel::goals() const
{
    QVariantList goals;
    const auto add = [&](const QString &key, const QString &text, const QString &name = {},
                         const ColumnsModel::Column *column = nullptr) {
        QVariantMap goal{{QStringLiteral("key"), key}, {QStringLiteral("text"), text}, {QStringLiteral("name"), name}};
        if (column) {
            goal[QStringLiteral("records")] = column->facts.filled;
            goal[QStringLiteral("archived")] = column->reading.medication.plan.archived;
        }
        goals.append(goal);
    };
    QVariantList mains = mainChoices();
    std::stable_sort(mains.begin(), mains.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap()[QStringLiteral("rank")].toInt() < b.toMap()[QStringLiteral("rank")].toInt();
    });
    if (!m_draft || mains.isEmpty())
        return goals;
    std::vector<const ColumnsModel::Column *> medications;
    for (const auto &column : m_columns.columns()) {
        if (column.shown && column.reading.kind == Kind::Medication)
            medications.push_back(&column);
    }
    for (const QVariant &main : mains) {
        const QString name = main.toMap()[QStringLiteral("name")].toString();
        add(QStringLiteral("with:") + main.toMap()[QStringLiteral("key")].toString(),
            tr("What goes with %1").arg(name.isEmpty() ? tr("(no name)") : isMood(name) ? tr("my mood") : name), name);
    }
    // What a medication does is asked about the main measure, whichever that is.
    // Those in use with the most records come first, as they are the likeliest to matter.
    std::stable_sort(medications.begin(), medications.end(), [](const auto *a, const auto *b) {
        const auto isOld = [](const auto *column) { return column->reading.medication.plan.archived; };
        return isOld(a) != isOld(b) ? isOld(b) : a->facts.filled > b->facts.filled;
    });
    for (const auto *column : medications) {
        const QString name = toQt(column->reading.name);
        add(QStringLiteral("dose:") + column->key, medications.size() == 1 ? tr("Whether my medication helps")
                                                                          : tr("Whether %1 helps").arg(name), name, column);
    }
    for (const auto *column : medications) {
        if (column->doses[QStringLiteral("skipped")].toInt() == 0)
            continue;
        add(QStringLiteral("skip:") + column->key, medications.size() == 1 ? tr("What happens when I skip a dose")
                : tr("When I skip %1").arg(toQt(column->reading.name)), toQt(column->reading.name), column);
    }
    // One choice is no question.
    if (goals.size() == 1)
        return {};
    if (!goals.isEmpty())
        add(QStringLiteral("look"), tr("I'm just looking"));
    return goals;
}

void TidyModel::setGoal(const QString &key)
{
    m_goal = key;
    if (key.startsWith(QStringLiteral("with:")))
        m_mainKey = key.section(u':', 1);
    emit changed();
}

QString TidyModel::goalText() const
{
    QString opens;
    for (const QVariant &choice : mainChoices()) {
        if (choice.toMap()[QStringLiteral("key")] == mainKey())
            opens = choice.toMap()[QStringLiteral("name")].toString();
    }
    QString added;
    for (const auto &column : m_columns.columns()) {
        if (column.key == m_goal.section(u':', 1) && !m_goal.startsWith(QStringLiteral("with:")))
            added = toQt(column.reading.name);
    }
    if (m_goal.isEmpty())
        return tr("You can skip this. It decides what your chart opens on, which is %1 for now.").arg(opens);
    return added.isEmpty() ? tr("Your chart will open on %1. Everything else can be added to it.").arg(opens)
                           : tr("Your chart will open on %1, with %2 on it already.").arg(opens, added);
}

void TidyModel::setError(const QString &error)
{
    m_error = error;
    emit changed();
}

void TidyModel::reject(const QString &fileName, const QString &title, const QString &fix)
{
    m_store.logRejected(fileName, {title});
    emit rejected({{QStringLiteral("title"), tr("%1 was not imported").arg(fileName)},
                   {QStringLiteral("first"), title},
                   {QStringLiteral("text"), fix}});
}

void TidyModel::reject(const std::vector<Problem> &problems)
{
    QStringList reasons;
    for (const Problem &problem : problems)
        reasons.append(toQt(problem.title));
    m_store.logRejected(m_fileName, reasons);
    emit rejected(ImportText::rejected(m_fileName, *m_draft, problems));
}

QStringList TidyModel::takenNames() const
{
    QStringList names;
    const Project *project = m_project();
    if (project && m_draft) {
        for (const DataSet &set : project->dataSets)
            names.append(toQt(set.reading.name));
        for (size_t i = 0; i < m_matches.size(); ++i) {
            if (isElsewhere(i))
                names.append(toQt(matched(i).reading.name));
        }
    }
    return names;
}

void TidyModel::findMatches()
{
    m_matches.clear();
    // Until the dates are clear, there is nothing to compare.
    if (!m_project() || !m_draft->dateColumnIsKnown() || !m_draft->dateOrder())
        return;
    m_matches = basset::findMatches(*m_draft, m_project()->dataSets);
    // What the project has itself comes first.
    auto others = basset::findMatches(*m_draft, m_others);
    for (size_t i = 0; i < m_matches.size(); ++i) {
        if (m_matches[i] || !others[i])
            continue;
        m_matches[i] = std::move(others[i]);
        m_matches[i]->set += m_project()->dataSets.size();
    }
}

const DataSet &TidyModel::matched(size_t column) const
{
    const auto &own = m_project()->dataSets;
    const size_t set = m_matches[column]->set;
    return set < own.size() ? own[set] : m_others[set - own.size()];
}

bool TidyModel::isElsewhere(size_t column) const
{
    return column < m_matches.size() && m_matches[column] && m_matches[column]->set >= m_project()->dataSets.size();
}

void TidyModel::putMatches(QList<ColumnsModel::Column> &columns) const
{
    for (int i = 0; i < columns.size(); ++i) {
        ColumnsModel::Column &column = columns[i];
        // The dates may be read in another way now.
        column.doses = column.shown && m_draft->dateColumnIsKnown() && m_draft->dateOrder()
            ? dosesIn(m_draft->records(size_t(i), true), column) : QVariantMap();
        column.match.clear();
        column.join = Join::Separate;
        column.repeat.clear();
        column.repeatIsNew = true;
        column.several = 0;
        const bool isReady = column.shown && m_draft->dateColumnIsKnown() && m_draft->dateOrder();
        if (const auto repeat = isReady ? m_draft->firstRepeat(size_t(i)) : std::nullopt)
            column.repeat = tr("%1 on %2").arg(toQt(shortened(simplified(repeat->text), 30)),
                                               QLocale().toString(toQt(repeat->when.day), QStringLiteral("MMM d, yyyy")));
        if (isReady)
            column.several = m_draft->timesWithSeveral(size_t(i));
        if (size_t(i) >= m_matches.size() || !m_matches[size_t(i)])
            continue;
        const Match &match = *m_matches[size_t(i)];
        // Whether the project has each of them already, as often as the file does.
        if (!column.repeat.isEmpty())
            column.repeatIsNew = !compare(matched(size_t(i)), m_draft->records(size_t(i), true),
                                          m_draft->readings[size_t(i)]).nothingNew();
        column.join = match.join;
        column.match = ImportText::match(toQt(matched(size_t(i)).reading.name), match.overlap, isElsewhere(size_t(i)));
    }
}

QVariantMap TidyModel::preview(size_t column) const
{
    constexpr size_t MostRows = 4;
    QStringList values;
    for (size_t row = 0; row < std::min(MostRows, m_draft->rowCount()); ++row)
        values.append(toQt(shortened(simplified(m_draft->cell(row, column)), 40)));
    return {{QStringLiteral("name"), toQt(m_draft->columnNames()[column])},
            {QStringLiteral("values"), values},
            {QStringLiteral("blank"), int(m_draft->rowCount()) - m_draft->facts[column].filled}};
}

QVariantMap TidyModel::dosesIn(const std::vector<Record> &records, const ColumnsModel::Column &column)
{
    if (!column.facts.fits(Kind::Medication) && column.reading.kind != Kind::Medication)
        return {};
    Reading reading = column.reading;
    reading.medication.unmarked = Unmarked::Unknown; // the question stays after it is answered
    const Course course = courseOf(records, reading);
    int taken = 0;
    int skipped = 0;
    for (const auto &[day, dose] : course.days) {
        taken += dose.taken;
        skipped += dose.skipped;
    }
    const QLocale locale;
    QStringList doses;
    if (course.doses.size() > 1) {
        const auto date = [&locale](Day day) { return locale.toString(toQt(day), QStringLiteral("MMM d, yyyy")); };
        constexpr size_t MostShown = 6;
        for (size_t i = 0; i < std::min(MostShown, course.spans.size()); ++i) {
            const DoseSpan &span = course.spans[i];
            const QString amount = span.amounts.empty() ? tr("Amount not known") : toQt(inWords(span.amounts));
            doses.append(tr("%1: %2 to %3").arg(amount, date(span.first), date(std::min(span.last, course.days.rbegin()->first))));
        }
        if (course.spans.size() > MostShown)
            doses.append(tr("and %1 more changes").arg(course.spans.size() - MostShown));
    }
    return {{QStringLiteral("text"), tr("%1 doses taken and %2 skipped.").arg(locale.toString(taken), locale.toString(skipped))},
            {QStringLiteral("skipped"), skipped},
            {QStringLiteral("count"), int(course.doses.size())},
            {QStringLiteral("spans"), doses},
            {QStringLiteral("unmarked"), int(course.unmarked.size())}};
}

QString TidyModel::aboutHealth(size_t column) const
{
    const Reading &reading = m_draft->readings[column];
    const ColumnFacts &facts = m_draft->facts[column];
    const std::vector<Record> records = m_draft->records(column, reading);
    if (records.empty())
        return {};
    const QLocale locale;
    const auto date = [&locale](const Record &record) {
        return locale.toString(toQt(record.when.day), QStringLiteral("MMM d, yyyy"));
    };
    const QString first = date(records.front());
    const QString last = date(records.back());
    const QString days = first == last ? tr("on %1").arg(first) : tr("from %1 to %2").arg(first, last);
    const QString count = locale.toString(qulonglong(records.size()));
    if (reading.kind == Kind::Medication)
        return tr("Doses you marked %1. Several in one day are one daily total. Doses you never marked are not in here, "
                  "because Health does not say whether you took them.").arg(days);
    if (reading.isAboutMood())
        return (records.size() == 1 ? tr("1 entry %1.").arg(days) : tr("%1 entries %2.").arg(count, days))
            + tr(" The chart shows one mood for each day: the average of your daily and momentary moods.");
    const auto range = [&](int decimals) {
        const QString low = locale.toString(facts.lowest, 'f', decimals);
        const QString high = locale.toString(facts.highest, 'f', decimals);
        return low == high ? low : tr("%1 to %2").arg(low, high);
    };
    if (!reading.unit.empty())
        return tr("Total time asleep each day: %1 hours, %2. A night counts for the day you woke up, and naps are included.")
            .arg(range(1), days);
    return tr("Total steps each day: %1, %2.").arg(range(0), days);
}

bool TidyModel::isData(size_t column) const
{
    if (m_draft->isDateOrTime(column))
        return false;
    // Until the user has chosen, any of the date columns could be the one.
    const auto &dates = m_draft->dateColumns();
    return m_draft->dateColumnIsKnown() || std::find(dates.begin(), dates.end(), column) == dates.end();
}
