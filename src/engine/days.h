// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "pieces.h"
#include "recipe.h"

#include <map>

// Works out the figures for each day from the smaller pieces, as a recipe says. My data keeps
// the figures of the built-in recipe. A project with a recipe of its own sees others, which are
// never saved, so that changing the recipe can't lose anything.
namespace basset {

std::string rounded(double value, int decimals);

// `today` is not over yet, so a day that reaches into it is left out.
std::map<Day, std::string> daysOf(std::vector<Piece> pieces, const DailyRecipe &recipe, Day today);

// What a project shows of a data set when it has a recipe of its own, in DataSet::workedOut.
// What the user logged, corrected or deleted counts in every project, whatever the recipe says.
// `until` is when the source was last read, and nothing without pieces.
void workOut(DataSet &set, const std::vector<Piece> &pieces, std::optional<Day> until, const Recipe &own,
             const Recipe &builtIn);

// Shows the data of that source the way a recipe starts with. The user can change it after that.
// Where it says the same as `before`, the recipe in use until now, the user's choices stay.
void showAs(const Recipe &recipe, const Recipe &before, Project &project);
// The other way: the file of a recipe with the way that the project shows its data now.
std::string withChoices(std::string text, const Project &project);

}
