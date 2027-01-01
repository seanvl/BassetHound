// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipefile.h"

#include "recipe.h"

#include <algorithm>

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
        // A recipe from before this setting works as if it said yes.
        static const Json Yes(true);
        const auto in = [&name](const Json &block) -> const Json & {
            const Json &value = block[name];
            return name == "weeklyLastsThroughOneMissed" && value.type() == Json::Null ? Yes : value;
        };
        const Json &before = in(from);
        const Json &after = in(to);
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

// The setting in that item, or in the recipe as a whole. Null if it isn't there.
const Json &settingIn(const Json &recipe, const std::string &item, std::string_view setting)
{
    const Json *place = &recipe;
    if (!item.empty())
        place = &itemIn(recipe, item == "Mood" ? "State of Mind" : item);
    while (!setting.empty()) {
        const std::size_t dot = std::min(setting.find('.'), setting.size());
        place = &(*place)[setting.substr(0, dot)];
        setting.remove_prefix(std::min(dot + 1, setting.size()));
    }
    return *place;
}
}

std::vector<RecipeChange> changesIn(const Json &from, const Json &to)
{
    std::vector<RecipeChange> changes;
    const auto compareItem = [&](const std::string &read) {
        const Json &before = itemIn(from, read);
        const Json &after = itemIn(to, read);
        const std::string name = itemName(read);
        if (before.type() == Json::Null || after.type() == Json::Null)
            changes.push_back({name, {}, before["name"].toText(), after["name"].toText()});
        else
            compare(before, after, name, {}, {"id", "data"}, changes); // what the data is, is no choice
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
    // Keep this in line with workOut() and showAs() in days.cpp, and mostCareful() in refresh.cpp.
    static const Words Not{"name", "pickedAtFirst", "needs.iOS", "workOut.joinStrengths", "workOut.strengthUnits",
                           "workOut.liquids.usedUpAtOnce", "workOut.liquids.poured", "workOut.unit",
                           "workOut.today"};
    return !isIn(Not, setting);
}

std::string writtenOut(const Json &file)
{
    std::string out;
    writeOut(file, {}, out);
    return out + "\n";
}

std::string valueOf(std::string_view text, const std::string &item, std::string_view setting)
{
    const Json recipe = Json::read(text).value_or(Json());
    return inWords(settingIn(recipe, item, setting));
}

std::string withSetting(std::string_view text, const std::string &item, std::string_view setting, const Json &value)
{
    std::string changed(text);
    const Json recipe = Json::read(text).value_or(Json());
    const Json &place = settingIn(recipe, item, setting);
    if (place.end() > place.start())
        changed.replace(place.start(), place.end() - place.start(), value.write());
    return changed;
}

std::string settingsInWords(std::string_view text)
{
    std::vector<RecipeMistake> mistakes;
    std::vector<RecipeSetting> settings;
    Recipe::read(text, mistakes, &settings);
    const auto listed = [](const std::vector<std::string> &words) {
        std::string list;
        for (std::size_t i = 0; i < words.size(); ++i)
            list += (i == 0 ? "" : i + 1 == words.size() ? " or " : ", ") + Json(words[i]).write();
        return list;
    };
    const auto range = [](const RecipeSetting &setting) {
        return " from " + std::to_string(setting.lowest) + " to " + std::to_string(setting.highest);
    };
    std::string out;
    std::string item;
    for (const RecipeSetting &setting : settings) {
        if (setting.item != item) {
            item = setting.item;
            out += "\n" + (item.empty() ? "The recipe as a whole" : item) + "\n";
        }
        const std::string choices = listed(setting.choices);
        std::string may;
        switch (setting.kind) {
        case RecipeSetting::Choice: may = setting.choices.size() == 1 ? "always " + choices : choices; break;
        case RecipeSetting::Several: may = "a list with any of " + choices; break;
        case RecipeSetting::YesNo: may = "true or false"; break;
        case RecipeSetting::Whole: may = setting.lowest == setting.highest ? "always " + std::to_string(setting.lowest)
                                                                           : "a whole number" + range(setting); break;
        case RecipeSetting::ChoiceOrWhole: may = choices + ", or a number of days" + range(setting); break;
        case RecipeSetting::ChoiceOrNumber: may = choices + ", or a number"; break;
        case RecipeSetting::Time: may = "a time, such as \"18:00\""; break;
        case RecipeSetting::Words: may = "a list of words"; break;
        case RecipeSetting::Text: may = "a text, such as " + Json(valueOf(text, item, setting.setting)).write(); break;
        case RecipeSetting::Groups: may = "a list of groups, the best first, each with a name and its lowest level"; break;
        }
        // Who made the recipe and what it is called is no rule.
        const bool isIdle = !countsInProject(setting.setting) && !(item.empty() && setting.setting == "name");
        out += "  " + setting.setting + (isIdle ? "*" : "") + ": " + may + "\n";
    }
    return out;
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
    std::string copy = withSetting(text, {}, "id", id);
    copy = withSetting(copy, {}, "name", name);
    copy = withSetting(copy, {}, "author", "Me");
    copy = withSetting(copy, {}, "version", 1);
    const Json now = Json::read(copy).value_or(Json());
    if (!isCopy && now["version"].end() > 0)
        copy.insert(now["version"].end(), ",\n  \"copiedFrom\": " + from.write());
    return copy;
}

}
