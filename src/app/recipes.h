// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"
#include "recipe.h"

#include <QList>

// How the app reads Apple Health, from the recipe that is built into it.
const basset::Recipe &healthRecipe();
const basset::Json &healthRecipeFile();

// The recipe that a project chose for that source, or null while the built-in one counts.
const basset::Json *ownRecipe(const basset::Project &project, const std::string &source);

// What Check for new data goes by for this project, and for the others that use the same data.
basset::Recipe rulesForCheck(const basset::Project &project, const QList<basset::Project> &all);

// The project with that recipe, which has to be without mistakes. The built-in one takes away
// what the project chose before. What the project shows has to be worked out again after this.
basset::Project withRecipe(basset::Project project, const basset::Json &file);
