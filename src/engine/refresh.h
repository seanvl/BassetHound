// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "importer.h"
#include "recipe.h"

#include <set>

// Looks for what is new in a source that the project already has data from, such as a health
// app. What is new is simply added. What could be a mistake is a question.
namespace basset {

struct Question
{
    enum What {
        Changed, // the source has another value now
        Gone, // the source does not have it anymore
        Twice, // the user logged it here, and the source has one that looks the same
    };
    struct Item
    {
        Record ours;
        Record theirs; // empty for Gone
    };

    What what = Changed;
    std::size_t set = 0; // the position in the project
    std::vector<Item> items;
    // Yes takes the source's value, takes it out here too, or counts the two as one.
    // Without an answer nothing is lost or added, and the question comes back next time.
    std::optional<bool> answer = {};
};

// What can be added to a data set without asking.
struct News
{
    std::size_t set = 0;
    std::vector<Record> added;
    // Figures for a day, such as steps, that the source has worked out anew.
    std::vector<Question::Item> updated;
};

struct Refresh
{
    std::vector<News> news;
    std::vector<Question> questions;
    std::vector<std::string> others; // columns that the project has no data set for
    std::map<std::size_t, std::vector<When>> aboutDay; // see DataSet::aboutDay

    // What the source says now about when medications are due, where that is something else. It is
    // no question and no news, so it is saved apart from those, see applyPlans().
    std::map<std::size_t, DosePlan> plans;

    bool nothingNew() const { return news.empty() && questions.empty(); }
};

// What a check goes by when several projects use the same data, which changes for all of them:
// the most careful of their recipes. So the user is asked if one of them says so, and entries
// may be the same one as far apart as the longest time. `used` has the recipe of each project,
// and `builtIn` counts for items that one leaves out.
Recipe mostCareful(const Recipe &builtIn, const std::vector<Recipe> &used);

// `draft` holds everything the recipe's source has now, and not only the
// latest. What this app saved there itself is not in it. `missing` are the ids of those the
// source no longer has.
Refresh lookForNews(const Project &project, const ImportDraft &draft, const Recipe &recipe,
                    const std::set<std::string> &missing = {});

// Puts the news in the project, and does what the answers say. A value that gives way moves
// to `replaced`. The user's own choice is marked as `here`, so it is not a question again.
void apply(const Refresh &refresh, Project &project);
void applyPlans(const Refresh &refresh, Project &project);

}
