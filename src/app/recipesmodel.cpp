// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipesmodel.h"

#include "convert.h"
#include "days.h"
#include "recipefile.h"
#include "recipes.h"
#include "recipetext.h"

#include <QDesktopServices>
#include <QLocale>
#include <QUrl>

#include <algorithm>

using namespace basset;

static std::optional<Json> read(const QByteArray &text)
{
    return Json::read({text.constData(), size_t(text.size())});
}

// A version and an author, as the file says it.
static QString about(const Json &file)
{
    return RecipesModel::tr("Version %1, by %2").arg(toQt(file["version"].write()), toQt(file["author"].toText()));
}

RecipesModel::RecipesModel(const QString &folder, Source source, QObject *parent)
    : QObject(parent), m_folder(folder), m_source(std::move(source))
{
}

const Json &RecipesModel::used() const
{
    const Project *project = m_source.project();
    const Json *own = project ? ownRecipe(*project, healthRecipe().source) : nullptr;
    return own ? *own : healthRecipeFile();
}

bool RecipesModel::isFor(const QString &source) const
{
    return toQt(healthRecipe().source) == source;
}

QString RecipesModel::folder() const
{
#ifdef Q_OS_IOS
    return tr("Files, On My iPhone or iPad, Basset Hound, Recipes");
#else
    return QDir::toNativeSeparators(m_folder.path());
#endif
}

QVariantMap RecipesModel::current() const
{
    const std::string now = used().write();
    const bool hasFile = std::any_of(m_files.begin(), m_files.end(), [&](const RecipeFolder::File &file) {
        const auto json = read(file.text);
        return json && json->write() == now;
    });
    return {{QStringLiteral("name"), toQt(used()["name"].toText())},
            {QStringLiteral("about"), about(used())},
            {QStringLiteral("hasFile"), hasFile}};
}

QVariantList RecipesModel::files() const
{
    QVariantList list;
    const std::string now = used().write();
    for (const RecipeFolder::File &file : m_files) {
        const auto json = read(file.text);
        const QStringList mistakes = mistakesIn(file.text);
        const bool isUsed = json && json->write() == now;
        const bool isSame = json && (*json)["id"].toText() == used()["id"].toText();
        QString name = json ? toQt((*json)["name"].toText()) : QString();
        if (name.isEmpty())
            name = file.key.section(u'/', -1);
        QString state;
        if (isUsed)
            state.clear(); // a mark next to the name says so
        else if (!mistakes.isEmpty())
            state = tr("It can't be used until this is fixed. A project that uses an earlier version keeps that.");
        else if (isSame)
            state = tr("This project uses another version of it.");
        // Only a copy that someone made with this app says where it began.
        if (json && mistakes.isEmpty() && (*json)["copiedFrom"]["id"].toText() == healthRecipe().id
            && (*json)["copiedFrom"]["version"].toNumber() < healthRecipe().version)
            state += (state.isEmpty() ? QString() : QStringLiteral(" "))
                + tr("The built-in recipe has changed since this copy was made.");
        list.append(QVariantMap{{QStringLiteral("key"), file.key},
                                {QStringLiteral("name"), name},
                                {QStringLiteral("about"), json && mistakes.isEmpty() ? about(*json) : QString()},
                                {QStringLiteral("file"), file.key},
                                {QStringLiteral("isBuiltIn"), file.isBuiltIn},
                                {QStringLiteral("isUsed"), isUsed},
                                {QStringLiteral("state"), state},
                                {QStringLiteral("mistakes"), mistakes}});
    }
    return list;
}

QVariantMap RecipesModel::chosen() const
{
    const Project *project = m_source.project();
    const auto json = read(m_chosen.text);
    QStringList changes;
    QStringList later;
    if (!project || m_chosen.key.isEmpty() || !json) {
        return {{QStringLiteral("key"), QString()}, {QStringLiteral("name"), QString()},
                {QStringLiteral("changes"), changes}, {QStringLiteral("days"), changes},
                {QStringLiteral("later"), later}, {QStringLiteral("hint"), QString()}};
    }
    bool isAboutDays = false;
    for (const RecipeChange &change : changesIn(used(), *json)) {
        (countsInProject(change.setting) ? changes : later).append(changeText(change));
        const bool isFigure = change.item == "Sleep" || change.item == "Steps";
        isAboutDays = isAboutDays || (isFigure && change.setting.rfind("workOut.", 0) == 0
                                      && countsInProject(change.setting));
    }
    Project after = withRecipe(*project, *json);
    m_source.workOut(after);
    const QStringList days = daysThatChange(*project, after, healthRecipe().source);
    QString hint;
    if (isAboutDays && days.isEmpty())
        hint = tr("No figure for a day changes now. For sleep and steps, the app may have to read Apple Health once more "
                  "first. Check for new data does that.");
    return {{QStringLiteral("key"), m_chosen.key},
            {QStringLiteral("name"), toQt((*json)["name"].toText())},
            {QStringLiteral("changes"), changes},
            {QStringLiteral("days"), days},
            {QStringLiteral("later"), later},
            {QStringLiteral("hint"), hint}};
}

void RecipesModel::open()
{
    m_problem = m_folder.prepare();
    m_message.clear();
    m_before.reset();
    m_hasChanged = false;
    m_chosen = {};
    m_editing = {};
    m_edited.clear();
    m_editError.clear();
    look();
}

void RecipesModel::look()
{
    m_files = m_folder.files();
    emit changed();
}

const RecipeFolder::File *RecipesModel::find(const QString &key) const
{
    const auto it = std::find_if(m_files.begin(), m_files.end(),
                                 [&](const RecipeFolder::File &file) { return file.key == key; });
    return it == m_files.end() ? nullptr : &*it;
}

void RecipesModel::choose(const QString &key)
{
    const RecipeFolder::File *file = find(key);
    m_chosen = file && mistakesIn(file->text).isEmpty() ? *file : RecipeFolder::File();
    m_message.clear();
    emit changed();
}

bool RecipesModel::save(const Project &project)
{
    if (!m_source.save(project))
        return false; // and that is on the screen already
    m_hasChanged = true;
    return true;
}

void RecipesModel::use()
{
    const Project *project = m_source.project();
    const auto json = read(m_chosen.text);
    if (!project || !json || m_chosen.key.isEmpty())
        return;
    const Project before = *project;
    if (!save(withRecipe(before, *json)))
        return;
    m_before = before;
    m_message = tr("This project now uses %1.").arg(toQt((*json)["name"].toText()));
    m_chosen = {};
    emit changed();
}

void RecipesModel::undo()
{
    if (!m_before || !m_source.project())
        return;
    // Only what use() changed. Weather may have come in since then.
    Project project = *m_source.project();
    project.recipes = m_before->recipes;
    project.mainSet = m_before->mainSet;
    for (DataSet &set : project.dataSets) {
        if (const DataSet *old = m_before->find(set.id))
            set.reading = old->reading;
    }
    if (!save(project))
        return;
    m_message = tr("This project uses %1 again.").arg(toQt(used()["name"].toText()));
    m_before.reset();
    emit changed();
}

QString RecipesModel::nameProblem(const QString &name) const
{
    const QString file = RecipeFolder::fileName(name);
    if (file.isEmpty())
        return tr("Type a name for your recipe, such as Nights from 8 PM.");
    const QString wanted = name.simplified();
    for (const RecipeFolder::File &other : m_files) {
        const auto json = read(other.text);
        if ((json && toQt((*json)["name"].toText()).compare(wanted, Qt::CaseInsensitive) == 0)
            || other.key.section(u'/', -1).compare(file + QStringLiteral(".json"), Qt::CaseInsensitive) == 0)
            return tr("There is a recipe with that name already. Type a different one.");
    }
    return {};
}

QString RecipesModel::saveAs(const QString &name, const std::string &text)
{
    const QString wanted = name.simplified();
    const QString file = RecipeFolder::fileName(name);
    const std::string id = "me/" + file.toLower().replace(u' ', u'-').toStdString();
    const QString problem = m_folder.add(file, QByteArray::fromStdString(copyOfRecipe(text, wanted.toStdString(), id)));
    if (problem.isEmpty())
        m_message = tr("%1 is in My recipes now.").arg(wanted);
    look();
    return problem;
}

QString RecipesModel::copy(const QString &key, const QString &name)
{
    const QString problem = nameProblem(name);
    if (!problem.isEmpty())
        return problem;
    const RecipeFolder::File *from = find(key);
    if (!key.isEmpty() && (!from || !mistakesIn(from->text).isEmpty()))
        return tr("That recipe can't be copied. Look in the folder again.");
    return saveAs(name, from ? from->text.toStdString() : writtenOut(used()));
}

QStringList RecipesModel::choices() const
{
    QStringList lines;
    const Project *project = m_source.project();
    const auto now = project ? Json::read(withChoices(writtenOut(used()), *project)) : std::nullopt;
    for (const RecipeChange &change : now ? changesIn(used(), *now) : std::vector<RecipeChange>())
        lines.append(changeText(change));
    return lines;
}

QString RecipesModel::saveChoices(const QString &name)
{
    const QString problem = nameProblem(name);
    if (!problem.isEmpty() || !m_source.project())
        return problem;
    // The file in the folder may have lines and notes that are nicer to read.
    std::string text = writtenOut(used());
    for (const RecipeFolder::File &file : m_files) {
        const auto json = read(file.text);
        if (json && json->write() == used().write())
            text = file.text.toStdString();
    }
    return saveAs(name, withChoices(text, *m_source.project()));
}

void RecipesModel::edit(const QString &key)
{
    const RecipeFolder::File *file = find(key);
    m_editing = file && !file->isBuiltIn && mistakesIn(file->text).isEmpty() ? *file : RecipeFolder::File();
    m_edited = m_editing.text.toStdString();
    m_editError.clear();
    m_message.clear();
    emit editingStarted();
    emit changed();
}

QVariantList RecipesModel::editingItems() const
{
    std::vector<RecipeMistake> mistakes;
    std::vector<RecipeSetting> settings;
    if (!m_editing.key.isEmpty())
        Recipe::read(m_edited, mistakes, &settings);
    QVariantList items;
    QVariantList rows;
    QString item;
    const auto finish = [&] {
        if (!rows.isEmpty())
            items.append(QVariantMap{{QStringLiteral("name"), item}, {QStringLiteral("settings"), rows}});
        rows.clear();
    };
    for (const RecipeSetting &setting : settings) {
        if (toQt(setting.item) != item) {
            finish();
            item = toQt(setting.item);
        }
        // What can't be changed, or does nothing in a project, would only be in the way.
        if (setting.item.empty() || setting.setting == "id" || setting.setting == "bringIn.read"
            || (setting.kind == RecipeSetting::Choice && setting.choices.size() < 2)
            || setting.kind == RecipeSetting::Groups || !countsInProject(setting.setting))
            continue;
        const QString value = toQt(valueOf(m_edited, setting.item, setting.setting));
        QStringList options;
        for (const std::string &choice : setting.choices)
            options.append(toQt(choice));
        const bool isNumber = setting.kind == RecipeSetting::Whole || setting.kind == RecipeSetting::ChoiceOrWhole
            || setting.kind == RecipeSetting::ChoiceOrNumber;
        QString label = settingName(setting.setting);
        label[0] = label[0].toUpper();
        QString hint;
        if (setting.kind == RecipeSetting::Time)
            hint = tr("A time such as 18:00");
        else if (setting.kind == RecipeSetting::Whole || setting.kind == RecipeSetting::ChoiceOrWhole)
            hint = tr("A whole number from %1 to %2").arg(setting.lowest).arg(setting.highest);
        const QString kind = setting.kind == RecipeSetting::Choice ? QStringLiteral("choice")
            : setting.kind == RecipeSetting::Several ? QStringLiteral("several")
            : setting.kind == RecipeSetting::Time ? QStringLiteral("time")
            : isNumber ? QStringLiteral("number") : QStringLiteral("text");
        rows.append(QVariantMap{{QStringLiteral("item"), item},
                                {QStringLiteral("setting"), toQt(setting.setting)},
                                {QStringLiteral("label"), label},
                                {QStringLiteral("kind"), kind},
                                {QStringLiteral("value"), value},
                                {QStringLiteral("options"), options},
                                {QStringLiteral("picked"), value.split(QStringLiteral(", "), Qt::SkipEmptyParts)},
                                {QStringLiteral("hint"), hint}});
    }
    finish();
    return items;
}

QVariantMap RecipesModel::editing() const
{
    return {{QStringLiteral("key"), m_editing.key},
            {QStringLiteral("name"), toQt(valueOf(m_edited, {}, "name"))},
            {QStringLiteral("error"), m_editError}};
}

void RecipesModel::enter(const QString &item, const QString &setting, const QString &value)
{
    std::vector<RecipeMistake> mistakes;
    std::vector<RecipeSetting> settings;
    Recipe::read(m_edited, mistakes, &settings);
    const auto it = std::find_if(settings.begin(), settings.end(), [&](const RecipeSetting &one) {
        return toQt(one.item) == item && toQt(one.setting) == setting;
    });
    if (m_editing.key.isEmpty() || it == settings.end())
        return;
    const std::string text = value.trimmed().toStdString();
    Json json(text);
    if (it->kind == RecipeSetting::Several) {
        json = Json::list();
        for (const QString &word : value.split(u'|', Qt::SkipEmptyParts))
            json.add(word.toStdString());
    } else if (it->kind == RecipeSetting::Whole || it->kind == RecipeSetting::ChoiceOrWhole
               || it->kind == RecipeSetting::ChoiceOrNumber) {
        bool isNumber = false;
        const double number = QLocale().toDouble(value.trimmed(), &isNumber);
        if (isNumber)
            json = Json(number);
    }
    m_edited = withSetting(m_edited, it->item, it->setting, json);
    Recipe::read(m_edited, mistakes);
    // The line says nothing to someone who doesn't see the file.
    m_editError = mistakes.empty() ? QString() : toQt(mistakes.front().title) + u' ' + toQt(mistakes.front().fix);
    emit changed();
}

bool RecipesModel::saveEdited()
{
    if (m_editing.key.isEmpty() || !m_editError.isEmpty())
        return false;
    const QString key = m_editing.key;
    if (m_edited != m_editing.text.toStdString()) {
        const int version = int(Json::read(m_edited).value_or(Json())["version"].toNumber());
        const std::string text = withSetting(m_edited, {}, "version", version + 1);
        m_editError = m_folder.change(key, m_editing.text, QByteArray::fromStdString(text));
        if (!m_editError.isEmpty()) {
            emit changed();
            return false;
        }
    }
    m_files = m_folder.files();
    edit({});
    choose(key); // to see what it does
    return true;
}

QVariantList RecipesModel::guide() const
{
    QVariantList parts;
    for (const QString &part : RecipeFolder::guide().split(QStringLiteral("\n# ")))
        parts.append(QVariantMap{{QStringLiteral("title"), part.section(u'\n', 0, 0)},
                                 {QStringLiteral("text"), part.section(u'\n', 1).trimmed()}});
    return parts;
}

void RecipesModel::openFolder()
{
    const bool isOpen = QDesktopServices::openUrl(QUrl::fromLocalFile(m_folder.path()));
    m_problem = isOpen ? QString()
                       : tr("The folder could not be opened from here. It is %1.").arg(QDir::toNativeSeparators(m_folder.path()));
    emit changed();
}
