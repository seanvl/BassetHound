// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "column.h"
#include "medication.h"
#include "project.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A recipe says how data from one source is read and shown. It is a JSON file that people can
// read and change, and it holds no code: it only picks from what the app knows how to do.
namespace basset {

// Something in a recipe that the app can't use. The recipe is then not used at all.
struct RecipeMistake
{
    int line = 0; // 1 is the first one, and 0 is the file as a whole
    std::string title;
    std::string fix;
};

// One setting of a recipe, and what it may say. The list comes from the checks themselves.
struct RecipeSetting
{
    enum Kind {
        Choice, // one of the choices
        Several, // any of the choices, as a list
        YesNo,
        Whole, // a whole number, from lowest to highest
        ChoiceOrWhole, // the one choice, or such a number
        ChoiceOrNumber, // the one choice, or any number
        Time,
        Words, // any words, as a list
        Text,
        Groups // of moods
    };
    std::string item; // what it reads, such as "Sleep"; empty for the recipe as a whole
    std::string setting; // such as "workOut.dayStartsAt"
    Kind kind = Text;
    std::vector<std::string> choices = {};
    int lowest = 0;
    int highest = 0;
};

// What every item has: what it is called, and what a later look at the source does.
struct RecipeItem
{
    std::string id; // given by the author of the recipe, and used in openOn
    std::string name;
    bool pickedAtFirst = false;
    // Whether the user is asked before a changed record takes the place of the old one.
    bool askWhenChanged = true;
    // Two entries this close together, one of them logged here, can be the same one.
    int sameEntryWithin = 30; // minutes
};

struct MoodRecipe : RecipeItem
{
    bool daily = true; // moods about a whole day
    bool momentary = true;
    Combine combine = Combine::Average;
    bool asYesNo = true;
    YesRule yes; // only what differs from what the app suggests anyway
    std::vector<MoodGroup> groups; // the same; empty for the suggested ones
};

// Sleep and steps: a figure for each day.
struct DailyRecipe : RecipeItem
{
    int dayStartsAt = 0; // minutes after midnight
    bool dayItEnds = true; // whether a stretch counts for the day it ends, not the day it starts
    bool overlapsOnce = true;
    std::vector<std::string> leaveOut; // the stages of a night that are not sleep
    std::string unit;
    bool isLength = true; // of time, as sleep is, and not something that was counted
    double unitsInHour = 1; // for a length of time
    int decimals = 0;
    bool withToday = false; // although it is not over
    bool asYesNo = false;
    YesRule yes;
};

struct MedicationRecipe : RecipeItem
{
    bool taken = true; // doses with this status are brought in
    bool skipped = true;
    MedicationNames names;
    MedicationChoices choices;
};

struct Recipe
{
    static constexpr int Format = 1; // the newest one this app knows

    std::string id; // the author and the source, such as "basset-hound/apple-health"
    std::string name;
    int version = 1;
    std::string author;
    // The recipe that this one started as a copy of, and its version then. Or empty.
    std::string copiedFrom;
    int copiedVersion = 0;
    std::string source; // such as "Apple Health"
    // Nothing for what the recipe leaves out.
    std::optional<MoodRecipe> mood;
    std::optional<DailyRecipe> sleep;
    std::optional<DailyRecipe> steps;
    std::optional<MedicationRecipe> medications;
    std::vector<std::string> openOn; // the ids of items the chart can open on, the best first

    // Reads the whole file before any of it is used. Nothing if it has a mistake, and then
    // `mistakes` has all that were found, in the order of the file. `settings` gets everything
    // that was looked for.
    static std::optional<Recipe> read(std::string_view text, std::vector<RecipeMistake> &mistakes,
                                      std::vector<RecipeSetting> *settings = nullptr);
};

// How a recipe calls a way to combine the entries of a day, and where a mood begins to be a yes.
const std::string &combineName(Combine combine);
inline constexpr const char *MiddleOfDays = "the middle of your own days";
inline constexpr const char *GoodDays = "Good days";
inline constexpr const char *RoughDays = "Rough days";

// What an item reads, in the words of the app.
std::string itemName(const std::string &read);

// What a recipe says about data that is already saved, and that is not saved with it.
void follow(const Recipe &recipe, DataSet &set);

}
