// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "library.h"

#include <algorithm>

namespace basset {
namespace {
constexpr int FileFormat = 1; // raise it when an older app could misread the file

// Every name that this app reads. All others are kept as they are, so a name that
// is missing here comes back after the app removes it.
const std::vector<std::string_view> LibraryNames{"format", "sort", "folders", "projects", "oneTap", "quietSources",
                                                 "savesToHealth", "leaveHealth"};
const std::vector<std::string_view> FolderNames{"id", "name", "in", "open"};
const std::vector<std::string_view> EntryNames{"id", "in", "opened", "favorite"};
}

const Folder *Library::find(const std::string &id) const
{
    const auto it = std::find_if(folders.begin(), folders.end(),
                                 [&](const Folder &folder) { return folder.id == id; });
    return it == folders.end() ? nullptr : &*it;
}

namespace {
Json listOf(const std::vector<std::string> &words)
{
    Json list = Json::list();
    for (const std::string &word : words)
        list.add(word);
    return list;
}

std::vector<std::string> wordsIn(const Json &list)
{
    std::vector<std::string> words;
    for (const Json &word : list.items())
        words.push_back(word.toText());
    return words;
}
}

Folder *Library::find(const std::string &id)
{
    return const_cast<Folder *>(static_cast<const Library *>(this)->find(id));
}

bool Library::isWithin(const std::string &inner, const std::string &outer) const
{
    // Counts the steps, so that a damaged file with a circle in it can't hang the app.
    const Folder *folder = find(inner);
    for (std::size_t steps = 0; folder && steps <= folders.size(); ++steps) {
        if (folder->id == outer)
            return true;
        folder = find(folder->parent);
    }
    return false;
}

void Library::removeFolder(const std::string &id)
{
    const Folder *gone = find(id);
    if (!gone)
        return;
    const std::string parent = gone->parent;
    folders.erase(folders.begin() + (gone - folders.data()));
    for (Folder &folder : folders) {
        if (folder.parent == id)
            folder.parent = parent;
    }
    for (auto &[project, entry] : projects) {
        if (entry.folder == id)
            entry.folder = parent;
    }
}

std::string Library::write() const
{
    Json folderList = Json::list();
    for (const Folder &folder : folders) {
        Json json = Json::object();
        json.set("id", folder.id);
        json.set("name", folder.name);
        json.set("in", folder.parent);
        json.set("open", folder.open);
        json.addMissing(folder.others);
        folderList.add(std::move(json));
    }
    Json projectList = Json::list();
    for (const auto &[id, entry] : projects) {
        Json json = Json::object();
        json.set("id", id);
        json.set("in", entry.folder);
        json.set("opened", entry.opened);
        json.set("favorite", entry.favorite);
        json.addMissing(entry.others);
        projectList.add(std::move(json));
    }
    Json json = Json::object();
    json.set("format", FileFormat);
    json.set("sort", sort);
    json.set("folders", std::move(folderList));
    json.set("projects", std::move(projectList));
    if (oneTap)
        json.set("oneTap", listOf(*oneTap));
    if (!quietSources.empty())
        json.set("quietSources", listOf(quietSources));
    if (savesToHealth)
        json.set("savesToHealth", true);
    if (!leaveHealth.empty())
        json.set("leaveHealth", listOf(leaveHealth));
    json.addMissing(others);
    return json.write();
}

std::optional<Library> Library::read(std::string_view text)
{
    const auto json = Json::read(text);
    if (!json)
        return std::nullopt;
    const double format = (*json)["format"].toNumber();
    if (format < 1 || format > FileFormat)
        return std::nullopt;

    Library library;
    library.sort = (*json)["sort"].toText();
    library.others = json->except(LibraryNames);
    if ((*json)["oneTap"].type() == Json::List)
        library.oneTap = wordsIn((*json)["oneTap"]);
    library.quietSources = wordsIn((*json)["quietSources"]);
    library.savesToHealth = (*json)["savesToHealth"].toBool();
    library.leaveHealth = wordsIn((*json)["leaveHealth"]);
    for (const Json &item : (*json)["folders"].items()) {
        Folder folder{item["id"].toText(), item["name"].toText(), item["in"].toText(),
                      item["open"].toBool(true), item.except(FolderNames)};
        if (!folder.id.empty() && !library.find(folder.id))
            library.folders.push_back(std::move(folder));
    }
    // Everything has to be somewhere the user can find it. A folder in a missing
    // folder, or inside itself, goes to the top.
    for (Folder &folder : library.folders) {
        if (!library.find(folder.parent) || library.isWithin(folder.parent, folder.id))
            folder.parent.clear();
    }
    for (const Json &item : (*json)["projects"].items()) {
        Entry entry{item["in"].toText(), item["opened"].toText(), item["favorite"].toBool(),
                    item.except(EntryNames)};
        if (!library.find(entry.folder))
            entry.folder.clear();
        library.projects[item["id"].toText()] = std::move(entry);
    }
    return library;
}

}
