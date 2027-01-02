// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "wizardmodel.h"

#include "convert.h"
#include "groups.h"
#include "recipefile.h"
#include "recipes.h"

#include <QLocale>

#include <algorithm>
#include <map>

using namespace basset;

namespace {
constexpr int ManyGoals = 8; // with more than this, alike ones share a button
constexpr int ManyMeasures = 5;

// The project's own recipes that leave out one kind of mood.
const QString KindsId = QStringLiteral("basset-hound/apple-health-moods-");

QString days(int count)
{
    return count == 1 ? WizardModel::tr("1 day") : WizardModel::tr("%1 days").arg(QLocale().toString(count));
}

Project withKinds(Project project, const QString &kinds)
{
    if (kinds == QStringLiteral("all"))
        return withRecipe(std::move(project), healthRecipeFile());
    const bool isDaily = kinds == QStringLiteral("daily");
    const QString name = isDaily ? WizardModel::tr("Apple Health, only whole-day moods")
                                 : WizardModel::tr("Apple Health, only moods at the time");
    Json read = Json::list();
    read.add(kinds.toStdString());
    const std::string copy = copyOfRecipe(writtenOut(healthRecipeFile()), name.toStdString(), (KindsId + kinds).toStdString());
    const auto recipe = Json::read(withSetting(copy, "Mood", "bringIn.kinds", read));
    return recipe ? withRecipe(std::move(project), *recipe) : project;
}
}

WizardModel::WizardModel(TidyModel &tidy, GroupsModel &groups, std::function<const Project *()> project, QObject *parent)
    : QObject(parent)
    , m_tidy(tidy)
    , m_groups(groups)
    , m_project(std::move(project))
    , m_picks([this] { return picksNow(); }, false)
{
    connect(&m_tidy, &TidyModel::changed, this, [this] {
        m_moodIsKnown = false;
        emit changed();
    });
}

const std::optional<DataSet> &WizardModel::mood() const
{
    if (!m_moodIsKnown) {
        m_mood.reset();
        if (m_mode == Importing) {
            m_mood = m_tidy.newMood(m_tidy.mainKey());
        } else if (const Project *project = m_project()) {
            const DataSet *main = project->mainMeasure();
            if (main && main->reading.isAboutMood())
                m_mood = *main;
        }
        m_moodIsKnown = true;
    }
    return m_mood;
}

int WizardModel::daysWithBothKinds() const
{
    if (!mood() || (m_mode == Importing ? !m_tidy.fromHealth() : mood()->source != healthRecipe().source))
        return 0;
    const auto &aboutDay = mood()->aboutDay;
    std::map<Day, std::pair<bool, bool>> found;
    for (const Record &record : mood()->records) {
        auto &[whole, momentary] = found[record.when.day];
        (std::binary_search(aboutDay.begin(), aboutDay.end(), record.when) ? whole : momentary) = true;
    }
    return int(std::count_if(found.begin(), found.end(),
                             [](const auto &day) { return day.second.first && day.second.second; }));
}

QStringList WizardModel::steps() const
{
    if (m_mode == Changing)
        return {m_step};
    if (m_mode != Importing || m_tidy.nothingNew())
        return {};
    QStringList steps;
    if (!m_tidy.fromHealth() && (m_tidy.dateColumns().size() > 1 || !m_tidy.dateOrders().isEmpty()))
        steps.append(QStringLiteral("date"));
    if (!m_tidy.repeats().isEmpty())
        steps.append(QStringLiteral("repeats"));
    if (!m_tidy.changedRows().isEmpty())
        steps.append(QStringLiteral("changed"));
    // The chart of a project that has one stays on what it is about.
    const Project *project = m_project();
    if (project && !project->mainMeasure() && !m_tidy.goals().isEmpty())
        steps.append(QStringLiteral("goal"));
    if (mood()) {
        const Reading reading = mood()->reading.asMood();
        const auto &records = mood()->records;
        // A mood that was only ever a yes or no has no levels to ask about.
        if (std::any_of(records.begin(), records.end(),
                        [&](const Record &record) { return reading.value(record.text).has_value(); }))
            steps.append(QStringLiteral("good"));
        if (project && !ownRecipe(*project, healthRecipe().source) && daysWithBothKinds() > 0)
            steps.append(QStringLiteral("kinds"));
    }
    return steps;
}

QString WizardModel::title() const
{
    if (m_step == QStringLiteral("date"))
        return m_tidy.dateColumns().size() > 1 ? tr("Which date says when it happened?") : tr("Which date is right?");
    if (m_step == QStringLiteral("repeats"))
        return tr("One or two?");
    if (m_step == QStringLiteral("changed"))
        return tr("Some older values have changed. Use the new ones?");
    if (m_step == QStringLiteral("goal"))
        return tr("What do you want to look into?");
    if (m_step == QStringLiteral("good"))
        return tr("What makes it a good day?");
    if (m_step == QStringLiteral("kinds"))
        return tr("Do both kinds of mood count?");
    return {};
}

QString WizardModel::text() const
{
    if (m_step == QStringLiteral("repeats"))
        return m_tidy.repeats();
    if (m_step == QStringLiteral("changed")) {
        QStringList lines;
        constexpr int MostShown = 3;
        const QList<int> rows = m_tidy.changedRows();
        for (const int row : rows.mid(0, MostShown)) {
            const QVariantMap match = m_tidy.columns()->index(row).data(ColumnsModel::MatchRole).toMap();
            lines.append(tr("%1: %2").arg(match[QStringLiteral("name")].toString(), match[QStringLiteral("example")].toString()));
        }
        if (rows.size() > MostShown)
            lines.append(tr("And %1 more like this.").arg(rows.size() - MostShown));
        return lines.join(u'\n');
    }
    if (m_step == QStringLiteral("goal"))
        return tr("Your chart opens on this. Everything else is kept.");
    if (m_step == QStringLiteral("good"))
        return tr("The app keeps your exact moods, so you can change this any time.");
    if (m_step == QStringLiteral("kinds")) {
        const int both = daysWithBothKinds();
        return tr("Apple Health asks how you feel right now, or how your whole day was. You have both, and %1 you have "
                  "both for the same day. If you never noticed, leave it as it is.")
            .arg(both == 1 ? tr("once") : tr("%1 times").arg(QLocale().toString(both)));
    }
    return {};
}

static QVariantMap option(const QString &key, const QString &text, const QString &hint, bool chosen, bool isUsual = false)
{
    return {{QStringLiteral("key"), key}, {QStringLiteral("text"), text}, {QStringLiteral("hint"), hint},
            {QStringLiteral("chosen"), chosen}, {QStringLiteral("isUsual"), isUsual}};
}

QVariantList WizardModel::options() const
{
    if (m_step == QStringLiteral("repeats"))
        return {option(QStringLiteral("1"), tr("They are separate"), tr("Both count"), m_tidy.repeatsCount() == 1),
                option(QStringLiteral("0"), tr("The same one twice"), tr("Only one counts"), m_tidy.repeatsCount() == 0)};
    if (m_step == QStringLiteral("changed"))
        return {option(QStringLiteral("new"), tr("Yes, use the new ones"), tr("The old ones are not deleted"), m_useNew, true),
                option(QStringLiteral("old"), tr("No, keep what I have"), tr("Anything that wasn't there yet still comes in"),
                       !m_useNew)};
    if (m_step == QStringLiteral("goal"))
        return goalOptions();
    if (m_step == QStringLiteral("good") && mood()) {
        const auto levels = daysAtLevels(daily(mood()->shown(), mood()->reading.asMood()));
        int good = 0;
        int all = 0;
        for (size_t i = 0; i < levels.size(); ++i) {
            all += levels[i];
            good += i > 3 ? levels[i] : 0; // the fourth one is Neutral
        }
        return {option(QStringLiteral("yes"), tr("Anything above Neutral"),
                       tr("Good: %1. Rough: %2.").arg(days(good), days(all - good)),
                       m_good == QStringLiteral("yes"), true),
                option(QStringLiteral("groups"), tr("Group it myself"), tr("Split and join the levels, with names of your own"),
                       m_good == QStringLiteral("groups")),
                option(QStringLiteral("levels"), tr("Keep all seven levels"), tr("From Very Unpleasant to Very Pleasant"),
                       m_good == QStringLiteral("levels"))};
    }
    if (m_step == QStringLiteral("kinds"))
        return {option(QStringLiteral("all"), tr("Yes, count them all"), tr("A day is the average of everything you logged"),
                       m_kinds == QStringLiteral("all"), true),
                option(QStringLiteral("daily"), tr("Only my whole-day moods"), tr("Days without one stay empty"),
                       m_kinds == QStringLiteral("daily")),
                option(QStringLiteral("momentary"), tr("Only how I felt at the time"), tr("Days without one stay empty"),
                       m_kinds == QStringLiteral("momentary"))};
    return {};
}

QVariantList WizardModel::goals() const
{
    return isChanging() ? m_goals : m_tidy.goals();
}

QString WizardModel::chosenGoal() const
{
    return !m_goal.isEmpty() || isChanging() ? m_goal : QStringLiteral("with:") + m_tidy.mainKey();
}

static QString startOf(const QString &key)
{
    return key.section(u':', 0, 0);
}

// Few enough get a button each.
bool WizardModel::isMany(const QString &what) const
{
    const QVariantList all = goals();
    const auto alike = std::count_if(all.begin(), all.end(), [&what](const QVariant &goal) {
        return startOf(goal.toMap()[QStringLiteral("key")].toString()) == what;
    });
    return all.size() > ManyGoals && alike > (what == QStringLiteral("with") ? ManyMeasures : 1);
}

QVariantList WizardModel::goalOptions() const
{
    const QString chosen = chosenGoal();
    const QString usual = m_goal.isEmpty() && !isChanging() && !m_answered.contains(QStringLiteral("goal")) ? chosen : QString();
    QVariantList options;
    QStringList done;
    const QVariantList all = goals();
    for (const QVariant &one : all) {
        const QVariantMap goal = one.toMap();
        const QString key = goal[QStringLiteral("key")].toString();
        const QString what = startOf(key);
        // The first measure is the likeliest one, so it is in sight.
        if (!isMany(what) || options.isEmpty()) {
            options.append(option(key, goal[QStringLiteral("text")].toString(), {}, key == chosen, key == usual));
            continue;
        }
        if (!done.contains(what)) {
            done.append(what);
            QVariantMap many = option(what + QStringLiteral(":*"), what == QStringLiteral("with") ? tr("What goes with something else")
                                      : what == QStringLiteral("dose") ? tr("Whether a medication helps") : tr("When I skip a medication"),
                                      {}, false);
            many[QStringLiteral("picks")] = true;
            options.append(many);
        }
        if (key == chosen) {
            for (QVariant &shown : options) {
                QVariantMap many = shown.toMap();
                if (many[QStringLiteral("key")] != what + QStringLiteral(":*"))
                    continue;
                many[QStringLiteral("chosen")] = true;
                many[QStringLiteral("hint")] = goal[QStringLiteral("name")];
                shown = many;
            }
        }
    }
    return options;
}

QVariantList WizardModel::picksNow() const
{
    QVariantList picks;
    const QVariantList all = m_picking.isEmpty() ? QVariantList() : goals();
    for (qsizetype i = 0; i < all.size(); ++i) {
        QVariantMap goal = all[i].toMap();
        const QString key = goal[QStringLiteral("key")].toString();
        if (startOf(key) != m_picking || i == 0)
            continue;
        const bool isMeasure = m_picking == QStringLiteral("with");
        goal[QStringLiteral("kind")] = int(isMeasure ? Kind::Number : Kind::Medication);
        goal[QStringLiteral("charted")] = isMeasure;
        picks.append(goal);
    }
    return picks;
}

QString WizardModel::pickTitle() const
{
    return m_picking.isEmpty() ? QString() : m_picking == QStringLiteral("with") ? tr("With what?") : tr("Which medication?");
}

void WizardModel::showPicks()
{
    QString picking;
    if (m_step == QStringLiteral("goal")) {
        const QVariantList all = goals();
        const QString chosen = chosenGoal();
        if (isMany(startOf(chosen)) && !all.isEmpty() && all.first().toMap()[QStringLiteral("key")] != chosen)
            picking = startOf(chosen);
    }
    if (picking != m_picking) {
        m_picking = picking;
        m_picks.startOver();
    }
    if (isPicking())
        m_picks.setTicked({chosenGoal()});
}

bool WizardModel::isReady() const
{
    if (m_step == QStringLiteral("date"))
        return m_tidy.dateColumn() >= 0 && (m_tidy.dateOrders().isEmpty() || m_tidy.dateOrder() >= 0);
    return m_step != QStringLiteral("repeats") || m_tidy.repeatsCount() >= 0;
}

void WizardModel::choose(const QString &key)
{
    if (m_step == QStringLiteral("repeats")) {
        m_tidy.setRepeatsCount(key.toInt());
    } else if (m_step == QStringLiteral("changed")) {
        m_useNew = key == QStringLiteral("new");
    } else if (m_step == QStringLiteral("goal")) {
        QString wanted = key;
        if (key.endsWith(QStringLiteral(":*"))) {
            // One of them is chosen from the start, so that there always is an answer.
            if (startOf(key) == m_picking)
                return;
            m_picking = startOf(key);
            wanted = picksNow().value(0).toMap()[QStringLiteral("key")].toString();
            m_picks.startOver();
        }
        m_goal = wanted;
        if (m_mode == Importing)
            m_tidy.setGoal(wanted);
    } else if (m_step == QStringLiteral("good")) {
        m_good = key;
        const QString about = m_mode == Importing ? m_tidy.mainKey() : QStringLiteral("saved");
        if (isGrouping() && mood() && m_grouped != about) {
            m_groups.startWith(*mood());
            m_grouped = about;
        }
    } else if (m_step == QStringLiteral("kinds")) {
        m_kinds = key;
    }
    showPicks();
    emit changed();
}

bool WizardModel::accept()
{
    if (!isReady() || (isGrouping() && !m_groups.check()))
        return false;
    if (m_step == QStringLiteral("changed")) {
        for (const int row : m_tidy.changedRows())
            m_tidy.columns()->setJoin(row, int(m_useNew ? Join::UseNew : Join::KeepOld));
    } else if (m_step == QStringLiteral("good") && m_mode == Importing) {
        // So that the screen with every detail says the same.
        ColumnsModel *columns = m_tidy.columns();
        for (int row = 0; row < columns->rowCount(); ++row) {
            if (columns->index(row).data(ColumnsModel::KeyRole).toString() == m_tidy.mainKey())
                columns->setAsYesNo(row, m_good != QStringLiteral("levels"));
        }
    }
    if (!m_step.isEmpty() && !m_answered.contains(m_step))
        m_answered.append(m_step);
    return true;
}

bool WizardModel::start()
{
    clear();
    m_mode = Importing;
    m_moodIsKnown = false;
    m_step = steps().value(0);
    showPicks();
    emit changed();
    return !m_step.isEmpty() || m_tidy.nothingNew();
}

bool WizardModel::next()
{
    if (!accept()) {
        emit changed();
        return true;
    }
    const QStringList all = steps();
    const int place = int(all.indexOf(m_step)) + 1;
    if (place >= all.size())
        return false;
    m_step = all[place];
    showPicks();
    emit changed();
    return true;
}

bool WizardModel::back()
{
    const QStringList all = steps();
    const int place = int(all.indexOf(m_step)) - 1;
    if (place < 0)
        return false;
    m_step = all[place];
    showPicks();
    emit changed();
    return true;
}

void WizardModel::putIn(Project &project) const
{
    if (m_mode != Importing && m_mode != Changing)
        return;
    const auto isAnswered = [this](const char *step) {
        return m_mode == Changing ? m_step == QLatin1String(step) : m_answered.contains(QLatin1String(step));
    };
    if (m_mode == Changing && isAnswered("goal")) {
        const std::string id = m_goal.section(u':', 1).toStdString();
        if (m_goal.startsWith(QStringLiteral("with:")) && project.find(id)) {
            if (project.mainSet != id)
                project.view.reset();
            project.mainSet = id;
        } else if (const ChartItem item(id); project.canShow(item) && !id.empty()) {
            project.layers.erase(std::remove(project.layers.begin(), project.layers.end(), item), project.layers.end());
            project.layers.insert(project.layers.begin(), item);
        }
    }
    const DataSet *main = project.mainMeasure();
    if (!main || !main->reading.isAboutMood())
        return;
    if (isAnswered("good")) {
        const auto it = std::find_if(project.dataSets.begin(), project.dataSets.end(),
                                     [main](const DataSet &set) { return set.id == main->id; });
        // A new column has it already, and the user may have changed it there after this.
        const auto &columns = m_tidy.columns()->columns();
        const bool isColumn = m_mode == Importing && std::any_of(columns.begin(), columns.end(), [&](const auto &column) {
            return column.key == m_tidy.mainKey() && !column.isJoined();
        });
        if (!isColumn && m_good != QStringLiteral("groups"))
            it->reading.asYesNo = m_good == QStringLiteral("yes");
        project.view.reset();
        if (m_good == QStringLiteral("groups")) {
            it->reading.groups = m_groups.chosen();
            project.view = View::Groups;
        }
    }
    if (isAnswered("kinds") && kindsNow(project) != m_kinds)
        project = withKinds(std::move(project), m_kinds);
}

void WizardModel::imported(int things)
{
    if (m_mode != Importing)
        return;
    if (things == 0) {
        clear();
        return;
    }
    m_goals.clear();
    for (const QVariant &goal : m_answered.contains(QStringLiteral("goal")) ? m_tidy.goals() : QVariantList()) {
        QVariantMap saved = goal.toMap();
        const QString key = saved[QStringLiteral("key")].toString();
        if (key.contains(u':'))
            saved[QStringLiteral("key")] = key.section(u':', 0, 0) + u':' + m_tidy.savedKey(key.section(u':', 1));
        m_goals.append(saved);
        if (key == m_goal)
            m_goal = saved[QStringLiteral("key")].toString();
    }
    m_summary = things == 1 ? tr("1 thing came in from %1.").arg(m_tidy.fileName())
                            : tr("%1 things came in from %2.").arg(things).arg(m_tidy.fileName());
    m_isNews = true;
    m_mode = Answered;
    m_step.clear();
    showPicks();
    m_grouped.clear();
    m_moodIsKnown = false;
    emit changed();
}

QString WizardModel::goodNow(const Project &project) const
{
    const View view = project.shownView();
    const DataSet *main = project.mainMeasure();
    return view == View::Groups ? QStringLiteral("groups")
        : main && main->reading.asYesNo ? QStringLiteral("yes") : QStringLiteral("levels");
}

QString WizardModel::kindsNow(const Project &project)
{
    const Json *recipe = ownRecipe(project, healthRecipe().source);
    const QString id = recipe ? toQt((*recipe)["id"].toText()) : QString();
    return id.startsWith(KindsId) ? id.mid(KindsId.size()) : recipe ? QString() : QStringLiteral("all");
}

QString WizardModel::answerTo(const QString &step) const
{
    const Project *project = m_project();
    const DataSet *main = project ? project->mainMeasure() : nullptr;
    if (!main)
        return {};
    if (step == QStringLiteral("date"))
        return m_summary.isEmpty() ? QString() : tr("The dates are read the way you said");
    if (step == QStringLiteral("repeats"))
        return tr("Counted the way you said");
    if (step == QStringLiteral("changed"))
        return m_useNew ? tr("The new ones are used") : tr("The old ones stay");
    if (step == QStringLiteral("goal")) {
        const QString wanted = m_goal.isEmpty() || m_goal.startsWith(QStringLiteral("with:"))
            ? QStringLiteral("with:") + toQt(main->id) : m_goal;
        for (const QVariant &goal : m_goals) {
            if (goal.toMap()[QStringLiteral("key")] == wanted)
                return goal.toMap()[QStringLiteral("text")].toString();
        }
        return toQt(main->reading.name);
    }
    if (!main->reading.isAboutMood())
        return {};
    if (step == QStringLiteral("good")) {
        const QString now = goodNow(*project);
        if (now == QStringLiteral("yes"))
            return main->reading.yes.isEmpty() ? tr("Anything above Neutral") : tr("What you chose as good");
        QStringList names;
        for (const MoodGroup &group : main->reading.groups)
            names.append(toQt(group.name));
        return now == QStringLiteral("groups") ? names.join(QStringLiteral(", ")) : tr("All seven levels");
    }
    const QString kinds = kindsNow(*project);
    return kinds == QStringLiteral("all") ? tr("They all count") : kinds == QStringLiteral("daily") ? tr("Only whole-day moods")
        : kinds.isEmpty() ? QString() : tr("Only moods at the time");
}

QVariantList WizardModel::answers() const
{
    QVariantList answers;
    if (m_mode != Answered)
        return answers;
    const QMap<QString, QString> questions{
        {QStringLiteral("date"), tr("When it happened")}, {QStringLiteral("repeats"), tr("The same amount twice")},
        {QStringLiteral("changed"), tr("Older values that changed")}, {QStringLiteral("goal"), tr("What you look into")},
        {QStringLiteral("good"), tr("What makes it a good day")}, {QStringLiteral("kinds"), tr("Which moods count")}};
    for (const QString &step : m_answered) {
        const QString answer = answerTo(step);
        // Which date and which values to use is settled once the records are saved.
        const bool canChange = step == QStringLiteral("goal") || step == QStringLiteral("good") || step == QStringLiteral("kinds");
        if (!answer.isEmpty())
            answers.append(QVariantMap{{QStringLiteral("step"), step}, {QStringLiteral("question"), questions[step]},
                                       {QStringLiteral("answer"), answer}, {QStringLiteral("canChange"), canChange}});
    }
    return answers;
}

bool WizardModel::change(const QString &step)
{
    const Project *project = m_project();
    if (m_mode != Answered || !project || !project->mainMeasure() || !m_answered.contains(step))
        return false;
    m_moodIsKnown = false;
    m_grouped.clear();
    m_mode = Changing;
    m_step = step;
    m_goalBefore = m_goal;
    m_good = goodNow(*project);
    m_kinds = kindsNow(*project);
    if (m_goal.isEmpty() || m_goal.startsWith(QStringLiteral("with:")))
        m_goal = QStringLiteral("with:") + toQt(project->mainSet.empty() ? project->mainMeasure()->id : project->mainSet);
    if (isGrouping())
        choose(m_good); // opens the groups
    showPicks();
    emit changed();
    return true;
}

void WizardModel::stopChanging(bool isSaved)
{
    if (m_mode != Changing)
        return;
    if (!isSaved)
        m_goal = m_goalBefore;
    m_mode = Answered;
    m_step.clear();
    showPicks();
    emit changed();
}

void WizardModel::closeNews()
{
    m_isNews = false;
    emit changed();
}

void WizardModel::clear()
{
    m_mode = Off;
    m_step.clear();
    m_answered.clear();
    m_goals.clear();
    m_goal.clear();
    m_good = QStringLiteral("yes");
    m_kinds = QStringLiteral("all");
    m_useNew = true;
    m_grouped.clear();
    m_picking.clear();
    m_summary.clear();
    m_mood.reset();
    m_moodIsKnown = false;
    emit changed();
}
