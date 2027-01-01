// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipesmodel.h"

#include "convert.h"
#include "recipefile.h"
#include "recipes.h"
#include "recipetext.h"

#include <QDesktopServices>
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
            state = tr("This project uses it.");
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

QString RecipesModel::copy(const QString &key, const QString &name)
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
    const RecipeFolder::File *from = find(key);
    if (!key.isEmpty() && (!from || !mistakesIn(from->text).isEmpty()))
        return tr("That recipe can't be copied. Look in the folder again.");
    const std::string text = from ? from->text.toStdString() : writtenOut(used());
    const std::string id = "me/" + file.toLower().replace(u' ', u'-').toStdString();
    const QString problem = m_folder.add(file, QByteArray::fromStdString(copyOfRecipe(text, wanted.toStdString(), id)));
    if (problem.isEmpty())
        m_message = tr("%1 is in My recipes now.").arg(wanted);
    look();
    return problem;
}

void RecipesModel::openFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_folder.path()));
}
