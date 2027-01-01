// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "json.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace basset {

struct Folder
{
    std::string id;
    std::string name;
    std::string parent; // the id of the folder it is in, or nothing at the top
    bool open = true; // whether the list shows what is in it
    Json others = {}; // what a newer app saved about it
};

// How the list of projects is arranged. It is kept apart from the projects, so
// that moving or opening one never rewrites its data, and losing this file loses
// no data.
struct Library
{
    struct Entry
    {
        std::string folder; // nothing at the top
        std::string opened; // date and time, or nothing if not known
        bool favorite = false;
        Json others = {}; // what a newer app saved about it
    };

    std::vector<Folder> folders;
    std::map<std::string, Entry> projects; // by id. One that is missing is at the top.
    std::string sort;
    // The data sets that can be logged with one tap, by id. Nothing until the user chose any.
    std::optional<std::vector<std::string>> oneTap = {};
    // Where data came from that needs no reminder that new entries stay in this app.
    std::vector<std::string> quietSources = {};
    // Whether moods that are logged here are saved in the health app too. Only the user turns
    // that on. `leaveHealth` are the ids of those that it still has and should not.
    bool savesToHealth = false;
    std::vector<std::string> leaveHealth = {};
    Json others = {}; // what else a newer app saved

    const Folder *find(const std::string &id) const;
    Folder *find(const std::string &id);
    // Whether `inner` is `outer`, or anywhere inside it.
    bool isWithin(const std::string &inner, const std::string &outer) const;
    // Deletes a folder. What was in it moves up to where the folder was.
    void removeFolder(const std::string &id);

    // The text of the library's file, and back. Nothing if the text is damaged or
    // comes from a newer app that this one could misread. What this app does not
    // know but can leave alone is kept, and written back as it was.
    std::string write() const;
    static std::optional<Library> read(std::string_view text);
};

}
