// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "json.h"

// What people do with the file of a recipe: compare it with another one, and copy it.
namespace basset {

// One rule that is not the same in two recipes.
struct RecipeChange
{
    std::string item; // what it reads, such as "Sleep"; empty for the recipe as a whole
    std::string setting; // such as "workOut.dayStartsAt"; empty if the whole item is only in one
    std::string before; // as a person would write it; empty if it wasn't there
    std::string after;
};

// The rules that differ. Who made a recipe, what it is called and its notes are no rules.
std::vector<RecipeChange> changesIn(const Json &from, const Json &to);

// Whether the setting does something in a recipe that a project chose. The others are about
// data that comes in, which every project shares, so they only count in the built-in recipe.
bool countsInProject(std::string_view setting);

// What a setting says, as a person would write it, and the same file with another value there.
// Everything else in the file stays as it is. A setting that isn't there is not added. `item`
// is what the item reads, such as "Sleep", or empty for the recipe as a whole.
std::string valueOf(std::string_view text, const std::string &item, std::string_view setting);
std::string withSetting(std::string_view text, const std::string &item, std::string_view setting, const Json &value);

// Every setting in that recipe with what it may say, for the guide. Those that do nothing in
// a project get a star.
std::string settingsInWords(std::string_view text);

// The file with a line for each setting, for people to read and change.
std::string writtenOut(const Json &file);

// The same recipe under a name and an id of its own, as version 1. Notes and the way the
// file is written stay as they are. `text` has to be a recipe without mistakes.
std::string copyOfRecipe(std::string_view text, const std::string &name, const std::string &id);

}
