// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipefile.h"

#include <algorithm>
#include <utility>

namespace basset {
namespace {
using Words = std::vector<std::string_view>;

bool isIn(const Words &words, std::string_view word)
{
    return std::find(words.begin(), words.end(), word) != words.end();
}

std::string inWords(const Json &value)
{
    if (value.type() == Json::Text)
        return value.toText();
    if (value.type() == Json::Null)
        return {};
    if (value.type() == Json::Bool)
        return value.toBool() ? "yes" : "no";
    if (value.type() == Json::List) {
        std::string text;
        for (const Json &item : value.items())
            text += (text.empty() ? "" : ", ") + inWords(item);
        return text;
    }
    if (value.type() != Json::Object)
        return value.write();
    // Such as a group of moods: its name, and then where it starts.
    std::string first;
    std::string others;
    for (std::size_t i = 0; i < value.names().size(); ++i) {
        if (value.names()[i] == "note")
            continue;
        const std::string text = inWords(value.at(i));
        if (first.empty())
            first = text;
        else
            others += (others.empty() ? "" : ", ") + text;
    }
    return others.empty() ? first : first + " (" + others + ")";
}

void compare(const Json &from, const Json &to, const std::string &item, const std::string &path, const Words &skipped,
             std::vector<RecipeChange> &changes)
{
    const auto look = [&](const std::string &name) {
        if (name == "note" || isIn(skipped, name))
            return;
        const Json &before = from[name];
        const Json &after = to[name];
        const std::string setting = path.empty() ? name : path + "." + name;
        if (before.type() == Json::Object || after.type() == Json::Object)
            compare(before, after, item, setting, {}, changes);
        else if (inWords(before) != inWords(after))
            changes.push_back({item, setting, inWords(before), inWords(after)});
    };
    for (const std::string &name : from.names())
        look(name);
    for (const std::string &name : to.names()) {
        if (from[name].type() == Json::Null)
            look(name);
    }
}

void writeOut(const Json &value, const std::string &indent, std::string &out)
{
    const bool isObject = value.type() == Json::Object;
    const bool isLong = std::any_of(value.items().begin(), value.items().end(), [](const Json &item) {
        return item.type() == Json::Object || item.type() == Json::List;
    });
    if (value.items().empty() || (!isObject && !isLong)) {
        out += value.write();
        return;
    }
    const std::string deeper = indent + "  ";
    out += isObject ? "{" : "[";
    for (std::size_t i = 0; i < value.items().size(); ++i) {
        out += (i == 0 ? "\n" : ",\n") + deeper;
        if (isObject)
            out += Json(value.names()[i]).write() + ": ";
        writeOut(value.at(i), deeper, out);
    }
    out += "\n" + indent + (isObject ? "}" : "]");
}

// What an item reads tells which one it is. Its id and name are up to the author.
const Json &itemIn(const Json &recipe, const std::string &read)
{
    static const Json Nothing;
    const auto &items = recipe["items"].items();
    const auto it = std::find_if(items.begin(), items.end(),
                                 [&](const Json &item) { return item["bringIn"]["read"].toText() == read; });
    return it == items.end() ? Nothing : *it;
}

// Where the value of a setting is on a line of the file. Nothing if it isn't there.
std::pair<std::size_t, std::size_t> valueOn(std::string_view text, int line, const std::string &name)
{
    std::size_t start = 0;
    for (int i = 1; i < line && start != std::string_view::npos; ++i) {
        start = text.find('\n', start);
        start += start == std::string_view::npos ? 0 : 1;
    }
    if (line < 1 || start == std::string_view::npos)
        return {0, 0};
    const std::size_t lineEnd = std::min(text.find('\n', start), text.size());
    const std::string key = "\"" + name + "\"";
    std::size_t at = text.find(key, start);
    if (at >= lineEnd)
        return {0, 0};
    at = text.find_first_not_of(" \t:", at + key.size());
    if (at >= lineEnd)
        return {0, 0};
    if (text[at] != '"')
        return {at, std::min(text.find_first_of(",} \t\r\n", at), text.size())};
    std::size_t end = at + 1;
    while (end < lineEnd && text[end] != '"')
        end += text[end] == '\\' ? 2 : 1;
    return {at, std::min(end + 1, lineEnd)};
}
}

std::vector<RecipeChange> changesIn(const Json &from, const Json &to)
{
    std::vector<RecipeChange> changes;
    const auto compareItem = [&](const std::string &read) {
        const Json &before = itemIn(from, read);
        const Json &after = itemIn(to, read);
        const std::string name = read == "State of Mind" ? "Mood" : read;
        if (before.type() == Json::Null || after.type() == Json::Null)
            changes.push_back({name, {}, before["name"].toText(), after["name"].toText()});
        else
            compare(before, after, name, {}, {"id"}, changes);
    };
    for (const Json &item : from["items"].items())
        compareItem(item["bringIn"]["read"].toText());
    for (const Json &item : to["items"].items()) {
        const std::string &read = item["bringIn"]["read"].toText();
        if (itemIn(from, read).type() == Json::Null)
            compareItem(read);
    }
    compare(from, to, {}, {},
            {"recipeFormat", "id", "name", "version", "copiedFrom", "author", "from", "license", "items"}, changes);
    return changes;
}

bool countsInProject(std::string_view setting)
{
    // Keep this in line with workOut() and showAs() in days.cpp.
    static const Words Not{"name", "pickedAtFirst", "needs.iOS", "bringIn.whenChanged", "bringIn.sameEntryWithin",
                           "workOut.joinStrengths", "workOut.strengthUnits", "workOut.liquids.usedUpAtOnce",
                           "workOut.liquids.poured", "workOut.unit", "workOut.today", "chart.openOn"};
    return !isIn(Not, setting);
}

std::string writtenOut(const Json &file)
{
    std::string out;
    writeOut(file, {}, out);
    return out + "\n";
}

std::string copyOfRecipe(std::string_view text, const std::string &name, const std::string &id)
{
    const auto original = Json::read(text);
    if (!original)
        return std::string(text);
    Json from = Json::object();
    from.set("id", (*original)["id"]);
    from.set("version", (*original)["version"]);
    const bool isCopy = (*original)["copiedFrom"].type() != Json::Null; // then it says where it began
    const std::vector<std::pair<std::string, std::string>> changes{
        {"id", Json(id).write()},
        {"name", Json(name).write()},
        {"version", isCopy ? "1" : "1,\n  \"copiedFrom\": " + from.write()},
        {"author", Json("Me").write()}};
    std::string copy(text);
    for (const auto &[setting, value] : changes) {
        // What was put in before has moved the lines.
        const auto now = Json::read(copy);
        const auto [start, end] = valueOn(copy, now ? (*now)[setting].line() : 0, setting);
        if (end > start)
            copy.replace(start, end - start, value);
    }
    // A file can be written in a way that misleads this, such as all on one line.
    const auto done = Json::read(copy);
    if (done && (*done)["id"].toText() == id && (*done)["name"].toText() == name && (*done)["version"].toNumber() == 1
        && (*done)["author"].toText() == "Me" && (*done)["copiedFrom"].type() == Json::Object
        && changesIn(*original, *done).empty())
        return copy;
    Json whole = Json::object();
    whole.set("recipeFormat", (*original)["recipeFormat"]);
    whole.set("id", id);
    whole.set("name", name);
    whole.set("version", 1);
    whole.set("copiedFrom", isCopy ? (*original)["copiedFrom"] : from);
    whole.set("author", "Me");
    whole.addMissing(*original);
    return writtenOut(whole);
}

}
