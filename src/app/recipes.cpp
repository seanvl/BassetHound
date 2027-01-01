// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipes.h"

#include <QFile>

using namespace basset;

const Recipe &healthRecipe()
{
    static const Recipe recipe = [] {
        QFile file(QStringLiteral(":/recipes/apple-health.json"));
        std::vector<RecipeMistake> mistakes;
        std::optional<Recipe> found;
        if (file.open(QIODevice::ReadOnly))
            found = Recipe::read(file.readAll().toStdString(), mistakes);
        // Only a mistake in the app itself leads here, and the tests look for one.
        if (!found)
            qFatal("The built-in recipe can't be used, line %d", mistakes.empty() ? 0 : mistakes.front().line);
        return *found;
    }();
    return recipe;
}
