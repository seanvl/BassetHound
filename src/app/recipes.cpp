// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipes.h"

#include "days.h"
#include "refresh.h"

#include <QFile>

#include <algorithm>

using namespace basset;

const Json &healthRecipeFile()
{
    static const Json file = [] {
        QFile file(QStringLiteral(":/recipes/apple-health.json"));
        return file.open(QIODevice::ReadOnly) ? Json::read(file.readAll().toStdString()).value_or(Json()) : Json();
    }();
    return file;
}

const Recipe &healthRecipe()
{
    static const Recipe recipe = [] {
        std::vector<RecipeMistake> mistakes;
        const std::optional<Recipe> found = Recipe::read(healthRecipeFile().write(), mistakes);
        // Only a mistake in the app itself leads here, and the tests look for one.
        if (!found)
            qFatal("The built-in recipe can't be used");
        return *found;
    }();
    return recipe;
}

const Json *ownRecipe(const Project &project, const std::string &source)
{
    const auto it = std::find_if(project.recipes.begin(), project.recipes.end(),
                                 [&](const Json &file) { return file["source"]["type"].toText() == source; });
    return it == project.recipes.end() ? nullptr : &*it;
}

Recipe rulesForCheck(const Project &project, const QList<Project> &all)
{
    const std::string &source = healthRecipe().source;
    std::vector<Recipe> used;
    for (const Project &other : all) {
        const bool isShared = std::any_of(project.dataSets.begin(), project.dataSets.end(), [&](const DataSet &set) {
            return set.source == source && other.find(set.id);
        });
        if (!isShared && other.id != project.id)
            continue;
        // One that this app can't follow doesn't count, and then the built-in one does.
        std::vector<RecipeMistake> mistakes;
        const Json *own = ownRecipe(other, source);
        const auto recipe = own ? Recipe::read(own->write(), mistakes) : std::nullopt;
        used.push_back(recipe.value_or(healthRecipe()));
    }
    return mostCareful(healthRecipe(), used);
}

Project withRecipe(Project project, const Json &file)
{
    std::vector<RecipeMistake> mistakes;
    const auto recipe = Recipe::read(file.write(), mistakes);
    if (!recipe)
        return project;
    const Json *old = ownRecipe(project, recipe->source);
    const auto before = old ? Recipe::read(old->write(), mistakes) : std::nullopt;
    showAs(*recipe, before.value_or(healthRecipe()), project);
    const auto isReplaced = [&](const Json &other) { return other["source"]["type"].toText() == recipe->source; };
    project.recipes.erase(std::remove_if(project.recipes.begin(), project.recipes.end(), isReplaced),
                          project.recipes.end());
    if (file.write() != healthRecipeFile().write())
        project.recipes.push_back(file);
    // How long a dose counts and the days that are worked out don't come from the old one any more.
    for (DataSet &set : project.dataSets) {
        if (set.source == recipe->source) {
            set.workedOut.reset();
            follow(*recipe, set);
        }
    }
    return project;
}
