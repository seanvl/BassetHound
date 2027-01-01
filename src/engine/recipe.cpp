// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recipe.h"

#include "groups.h"
#include "json.h"
#include "text.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace basset {
namespace {
constexpr std::size_t LargestFile = 256 * 1024;

using Words = std::vector<std::string>;

std::string quoted(std::string_view text)
{
    return "\u201c" + shortened(text, 60) + "\u201d";
}

std::string listed(const Words &words)
{
    std::string text;
    for (std::size_t i = 0; i < words.size(); ++i)
        text += (i == 0 ? "" : i + 1 == words.size() ? " or " : ", ") + quoted(words[i]);
    return text;
}

// How many letters have to change to turn one word into the other.
std::size_t difference(const std::string &a, const std::string &b)
{
    std::vector<std::size_t> row(b.size() + 1);
    for (std::size_t j = 0; j <= b.size(); ++j)
        row[j] = j;
    for (std::size_t i = 1; i <= a.size(); ++i) {
        std::size_t before = std::exchange(row[0], i);
        for (std::size_t j = 1; j <= b.size(); ++j) {
            const std::size_t above = row[j];
            row[j] = std::min({above + 1, row[j - 1] + 1, before + (a[i - 1] == b[j - 1] ? 0 : 1)});
            before = above;
        }
    }
    return row[b.size()];
}

std::string written(const Json &value)
{
    return value.type() == Json::Text ? quoted(value.toText()) : shortened(value.write(), 60);
}

// What the whole check collects.
struct Found
{
    std::vector<RecipeMistake> &mistakes;
    std::vector<RecipeSetting> *settings; // or null
    std::string item; // the one that is being read
};

// The settings between one pair of { and }. Each one is asked for by its name, and finish()
// reports what nobody asked for. So a misspelled setting is never ignored silently.
class Block
{
public:
    // `path` is what comes before the name of a setting.
    Block(const Json &json, std::string name, std::string path, Found &found)
        : m_json(json), m_name(std::move(name)), m_path(std::move(path)), m_found(found)
    {
        if (json.type() != Json::Object)
            wrong(json.line(), quoted(m_name) + " has to be a group of settings.", "Put them between { and }.");
    }

    const Json &json() const { return m_json; }
    bool has(const char *name) { return ask(name).type() != Json::Null; }

    void wrong(int line, std::string title, std::string fix)
    {
        m_found.mistakes.push_back({line, std::move(title), std::move(fix)});
    }
    void wrongValue(const char *name, const Json &value, const std::string &fix)
    {
        wrong(value.line(), quoted(name) + " is " + written(value) + ".", fix);
    }

    // Null when it is missing, which is a mistake.
    const Json &need(const char *name)
    {
        const Json &value = ask(name);
        if (value.type() == Json::Null && m_json.type() == Json::Object)
            wrong(m_json.line(), quoted(name) + " is missing in " + quoted(m_name) + ".",
                  "Add it, or copy it from the built-in recipe.");
        return value;
    }

    Block block(const char *name)
    {
        static const Json Empty = Json::object();
        const Json &value = need(name);
        return Block(value.type() == Json::Null ? Empty : value, name, m_path + name + ".", m_found);
    }

    // One that is in a list.
    Block inside(const Json &item, std::string name) { return Block(item, std::move(name), {}, m_found); }

    void note(const char *name, RecipeSetting::Kind kind, Words choices = {}, int lowest = 0, int highest = 0)
    {
        if (m_found.settings)
            m_found.settings->push_back({m_found.item, m_path + name, kind, std::move(choices), lowest, highest});
    }

    std::string text(const char *name)
    {
        note(name, RecipeSetting::Text);
        const Json &value = need(name);
        if (value.type() != Json::Null && (value.type() != Json::Text || trimmed(value.toText()).empty()))
            wrongValue(name, value, "Write a text between quotation marks.");
        return value.toText();
    }

    bool flag(const char *name)
    {
        note(name, RecipeSetting::YesNo);
        const Json &value = need(name);
        if (value.type() != Json::Null && value.type() != Json::Bool)
            wrongValue(name, value, "Write true or false, without quotation marks.");
        return value.toBool();
    }

    int whole(const char *name, int lowest, int highest)
    {
        note(name, RecipeSetting::Whole, {}, lowest, highest);
        const Json &value = need(name);
        const double number = value.toNumber(lowest);
        const bool fits = value.type() == Json::Number && number >= lowest && number <= highest
            && number == std::floor(number);
        if (value.type() != Json::Null && !fits) {
            wrongValue(name, value, "Write a whole number from " + std::to_string(lowest) + " to "
                                        + std::to_string(highest) + ".");
        }
        return fits ? static_cast<int>(number) : lowest;
    }

    // The place of the word in the list. Anything else is a mistake, and then it is 0.
    std::size_t choice(const char *name, const Words &words)
    {
        note(name, RecipeSetting::Choice, words);
        const Json &value = need(name);
        const auto it = std::find(words.begin(), words.end(), value.toText());
        if (value.type() == Json::Text && it != words.end())
            return static_cast<std::size_t>(it - words.begin());
        if (value.type() != Json::Null)
            wrongValue(name, value, "Write " + listed(words) + ".");
        return 0;
    }

    // Words from the list, or any words if it is empty.
    Words words(const char *name, const Words &known = {})
    {
        note(name, known.empty() ? RecipeSetting::Words : RecipeSetting::Several, known);
        const Json &value = need(name);
        Words found;
        if (value.type() == Json::Null)
            return found;
        bool fits = value.type() == Json::List;
        for (const Json &item : value.items()) {
            const std::string &word = item.toText();
            if (item.type() != Json::Text || trimmed(word).empty()
                || (!known.empty() && std::find(known.begin(), known.end(), word) == known.end()))
                fits = false;
            found.push_back(word);
        }
        if (!fits) {
            wrongValue(name, value, known.empty() ? "Write a list of words, such as [\"one\", \"two\"]."
                                                  : "Write a list with " + listed(known) + " in it.");
        }
        return found;
    }

    // A time of day such as "18:00", in minutes.
    int time(const char *name)
    {
        note(name, RecipeSetting::Time);
        const Json &value = need(name);
        const std::string &text = value.toText();
        const auto digit = [&text](std::size_t place) { return text[place] >= '0' && text[place] <= '9'; };
        if (text.size() == 5 && digit(0) && digit(1) && text[2] == ':' && digit(3) && digit(4)) {
            const int hour = (text[0] - '0') * 10 + text[1] - '0';
            const int minute = (text[3] - '0') * 10 + text[4] - '0';
            if (hour < 24 && minute < 60)
                return hour * 60 + minute;
        }
        if (value.type() != Json::Null)
            wrongValue(name, value, "Write a time such as \u201c18:00\u201d.");
        return 0;
    }

    // These words, or a whole number. Nothing for the words.
    std::optional<int> wordsOrWhole(const char *name, const std::string &words, int lowest, int highest)
    {
        note(name, RecipeSetting::ChoiceOrWhole, {words}, lowest, highest);
        const Json &value = need(name);
        if (value.type() == Json::Null || (value.type() == Json::Text && value.toText() == words))
            return std::nullopt;
        const double number = value.toNumber(lowest - 1);
        if (number >= lowest && number <= highest && number == std::floor(number))
            return static_cast<int>(number);
        wrongValue(name, value, "Write " + quoted(words) + ", or a number of days from " + std::to_string(lowest)
                                    + " to " + std::to_string(highest) + ".");
        return std::nullopt;
    }

    void finish()
    {
        if (m_json.type() != Json::Object)
            return;
        for (std::size_t i = 0; i < m_json.names().size(); ++i) {
            const std::string &name = m_json.names()[i];
            if (name == "note")
                continue; // for people, as often as they like
            const int line = m_json.at(i).line();
            if (std::find(m_json.names().begin(), m_json.names().begin() + static_cast<std::ptrdiff_t>(i), name)
                != m_json.names().begin() + static_cast<std::ptrdiff_t>(i)) {
                wrong(line, quoted(name) + " is there twice in " + quoted(m_name) + ".", "Take one of them out.");
                continue;
            }
            if (std::find(m_asked.begin(), m_asked.end(), name) != m_asked.end())
                continue;
            const auto nearest = std::min_element(m_asked.begin(), m_asked.end(), [&](const auto &a, const auto &b) {
                return difference(lower(name), lower(a)) < difference(lower(name), lower(b));
            });
            const bool isNear = nearest != m_asked.end()
                && difference(lower(name), lower(*nearest)) <= 1 + name.size() / 4;
            wrong(line, "The app doesn't know the setting " + quoted(name) + " in " + quoted(m_name) + ".",
                  isNear ? "Did you mean " + quoted(*nearest) + "?" : "Take it out, or check how it is spelled.");
        }
    }

private:
    const Json &ask(const char *name)
    {
        if (std::find(m_asked.begin(), m_asked.end(), name) == m_asked.end())
            m_asked.emplace_back(name);
        return m_json[name];
    }

    const Json &m_json;
    std::string m_name;
    std::string m_path;
    Found &m_found;
    Words m_asked;
};

int levelIn(Block &block, const char *name)
{
    Words levels;
    for (int level = -3; level <= 3; ++level)
        levels.emplace_back(moodLevelName(level));
    return static_cast<int>(block.choice(name, levels)) - 3;
}

Combine combineIn(Block &block, const char *name, Kind kind)
{
    Reading reading;
    reading.kind = kind;
    Words words;
    const auto choices = combineChoices(reading);
    for (const Combine choice : choices)
        words.push_back(combineName(choice));
    return choices[block.choice(name, words)];
}

// The names of the two sides, where they are not the ones the app has anyway.
void namesIn(Block &show, YesRule &rule, const char *yes, const char *no)
{
    Block yesBlock = show.block("yes");
    const std::string name = yesBlock.text("name");
    if (name != yes)
        rule.yes = name;
    yesBlock.choice("when", {"above"});
    const int level = levelIn(yesBlock, "level");
    if (level == 3)
        yesBlock.wrongValue("level", yesBlock.json()["level"], "No mood is above that one. Write a lower one.");
    else if (level != 0)
        rule.from = level + 1;
    yesBlock.finish();
    Block noBlock = show.block("no");
    const std::string other = noBlock.text("name");
    if (other != no)
        rule.no = other;
    noBlock.finish();
}

std::vector<MoodGroup> groupsIn(Block &show)
{
    show.note("groupsToStartWith", RecipeSetting::Groups);
    const Json &list = show.need("groupsToStartWith");
    std::vector<MoodGroup> groups;
    std::vector<RecipeMistake> wrong;
    Found inside{wrong, nullptr, {}}; // these are no settings of their own
    for (const Json &item : list.items()) {
        Block block(item, "groupsToStartWith", {}, inside);
        MoodGroup group;
        group.name = block.text("name");
        group.from = levelIn(block, "lowest");
        block.finish();
        groups.push_back(std::move(group));
    }
    for (RecipeMistake &mistake : wrong)
        show.wrong(mistake.line, std::move(mistake.title), std::move(mistake.fix));
    if (list.type() != Json::Null && !areWhole(groups)) {
        show.wrong(list.line(), "The groups of moods don't cover all seven levels.",
                   "Put at least two groups in order, the best first. "
                   "The last one has to start at \u201cVery Unpleasant\u201d.");
    }
    const auto usual = suggestedGroups();
    const auto isSame = [](const MoodGroup &a, const MoodGroup &b) { return a.name == b.name && a.from == b.from; };
    return std::equal(groups.begin(), groups.end(), usual.begin(), usual.end(), isSame) ? std::vector<MoodGroup>() : groups;
}

// Where yes starts for a figure, if it is not left to the app.
void yesIn(Block &show, YesRule &rule)
{
    Block yes = show.block("yes");
    rule.below = yes.choice("when", {"at least", "at most"}) == 1;
    yes.note("value", RecipeSetting::ChoiceOrNumber, {MiddleOfDays});
    const Json &value = yes.need("value");
    if (value.type() == Json::Number)
        rule.from = value.toNumber();
    else if (value.type() != Json::Null && value.toText() != MiddleOfDays)
        yes.wrongValue("value", value, "Write a number, or \u201cthe middle of your own days\u201d.");
    yes.finish();
}

void readItem(RecipeItem &item, Block &block, Block &bringIn, bool isFigure)
{
    item.name = block.text("name");
    item.pickedAtFirst = block.flag("pickedAtFirst");
    if (isFigure) {
        item.askWhenChanged = bringIn.choice("whenChanged", {"use the new figure", "ask"}) == 1;
        return;
    }
    // What a person entered is never replaced without a question, whoever wrote the recipe.
    bringIn.choice("whenChanged", {"ask"});
    bringIn.note("sameEntryWithin", RecipeSetting::Text);
    const Json &within = bringIn.need("sameEntryWithin");
    const std::string &text = within.toText();
    const auto space = text.find(' ');
    const auto minutes = readPlainNumber(std::string_view(text).substr(0, std::min(space, text.size())));
    const std::string unit = space == std::string::npos ? std::string() : text.substr(space + 1);
    if (minutes && *minutes >= 0 && *minutes <= 720 && *minutes == std::floor(*minutes)
        && (unit == "minutes" || unit == "minute"))
        item.sameEntryWithin = static_cast<int>(*minutes);
    else if (within.type() != Json::Null)
        bringIn.wrongValue("sameEntryWithin", within,
                           "Write a number of minutes up to 720, such as \u201c30 minutes\u201d.");
}

// The app only knows how to read an item on this version of iOS and newer ones.
void readNeeds(Block &block, int ios)
{
    Block needs = block.block("needs");
    const Json &version = needs.need("iOS");
    if (version.type() != Json::Null && version.toNumber() != ios)
        needs.wrongValue("iOS", version, "Write " + std::to_string(ios) + ". Apple Health has this since then.");
    needs.finish();
}

// What the data is. A recipe can say it, for people and for what may be done with the data. But
// the source decides it, so anything else is a mistake. `reason` is why, for whether it adds up.
void readData(Block &block, bool addsUp, const char *timing, const std::string &reason, bool hasEmptyDay = true)
{
    if (!block.has("data"))
        return;
    Block data = block.block("data");
    const auto check = [&data](const char *name, const std::string &word, const std::string &why) {
        const Json &value = data.need(name);
        if (value.type() != Json::Null && value.toText() != word)
            data.wrongValue(name, value, why + "Write " + quoted(word) + ".");
    };
    check("type", "number", {});
    check("addsUp", addsUp ? "yes" : "no", reason + " ");
    check("timing", timing, {});
    if (hasEmptyDay)
        check("emptyDay", "unknown", "Nobody knows what a day without a record was. ");
    data.finish();
}

MoodRecipe readMood(Block &block, Block &bringIn)
{
    MoodRecipe mood;
    readData(block, false, "moment", "Two moods can't be added up.");
    readNeeds(block, 18);
    readItem(mood, block, bringIn, false);
    const Words kinds = bringIn.words("kinds", {"daily", "momentary"});
    mood.daily = std::find(kinds.begin(), kinds.end(), "daily") != kinds.end();
    mood.momentary = std::find(kinds.begin(), kinds.end(), "momentary") != kinds.end();
    if (bringIn.json()["kinds"].type() == Json::List && kinds.empty())
        bringIn.wrongValue("kinds", bringIn.json()["kinds"],
                           "Write at least one of \u201cdaily\u201d and \u201cmomentary\u201d.");
    bringIn.choice("keep", {"each entry"});

    Block workOut = block.block("workOut");
    mood.combine = combineIn(workOut, "severalInOneDay", Kind::Mood);
    workOut.finish();

    Block show = block.block("show");
    mood.asYesNo = show.choice("as", {"yes or no", "mood"}) == 0;
    show.choice("detail", {"mood"});
    Block scale = show.block("scale");
    for (const auto &[name, end] : {std::pair("Very Unpleasant", -1), std::pair("Very Pleasant", 1)}) {
        const Json &value = scale.need(name);
        if (value.type() != Json::Null && (value.type() != Json::Number || value.toNumber() != end))
            scale.wrongValue(name, value, "Write " + std::to_string(end) + ". That is how Apple Health counts.");
    }
    scale.finish();
    namesIn(show, mood.yes, GoodDays, RoughDays);
    mood.groups = groupsIn(show);
    show.finish();
    return mood;
}

DailyRecipe readDaily(Block &block, Block &bringIn, bool isSleep)
{
    DailyRecipe daily;
    readData(block, true, isSleep ? "span" : "whole day", "The app takes the total of a day, so it has to add up.");
    readItem(daily, block, bringIn, true);
    bringIn.choice("keep", {isSleep ? "each stretch" : "total for each hour"});

    Block workOut = block.block("workOut");
    workOut.choice("severalInOneDay", {"total"});
    if (isSleep) {
        daily.leaveOut = workOut.words("leaveOut", {"in bed", "awake"});
        daily.dayStartsAt = workOut.time("dayStartsAt");
        daily.dayItEnds = workOut.choice("countsFor", {"the day it ends", "the day it starts"}) == 0;
        daily.overlapsOnce = workOut.choice("overlaps", {"count once", "add up"}) == 0;
        const bool isHours = workOut.choice("unit", {"hours", "minutes"}) == 0;
        daily.unit = isHours ? "hours" : "minutes";
        daily.unitsInHour = isHours ? 1 : 60;
    } else {
        daily.isLength = false;
        daily.dayItEnds = false;
        daily.dayStartsAt = workOut.time("dayStartsAt");
        if (daily.dayStartsAt % 60 != 0)
            workOut.wrongValue("dayStartsAt", workOut.json()["dayStartsAt"],
                               "Write a whole hour, such as \u201c04:00\u201d. The app has the steps of each hour.");
    }
    daily.decimals = workOut.whole("decimals", 0, 4);
    daily.withToday = workOut.choice("today", {"leave out", "bring in"}) == 1;
    workOut.finish();

    Block show = block.block("show");
    daily.asYesNo = show.choice("as", {"number", "yes or no"}) == 1;
    yesIn(show, daily.yes);
    show.finish();
    return daily;
}

MedicationRecipe readMedications(Block &block, Block &bringIn)
{
    MedicationRecipe medication;
    // For days without a record, see daysWithoutRecord below.
    readData(block, true, "moment", "The app takes the total of a day, so it has to add up.", false);
    readNeeds(block, 26);
    readItem(medication, block, bringIn, false);
    bringIn.choice("keep", {"each dose"});
    const Words statuses = bringIn.words("statuses", {"taken", "skipped"});
    medication.taken = std::find(statuses.begin(), statuses.end(), "taken") != statuses.end();
    medication.skipped = std::find(statuses.begin(), statuses.end(), "skipped") != statuses.end();
    if (bringIn.json()["statuses"].type() == Json::List && !medication.taken)
        bringIn.wrongValue("statuses", bringIn.json()["statuses"], "It needs at least \u201ctaken\u201d.");

    Block workOut = block.block("workOut");
    workOut.choice("oneItemFor", {"each medication"});
    MedicationNames &names = medication.names;
    names.join = workOut.flag("joinStrengths");
    names.units = workOut.words("strengthUnits", MedicationNames().units);
    Block liquids = workOut.block("liquids");
    names.usedUpAtOnce = liquids.words("usedUpAtOnce");
    names.poured = liquids.words("poured");
    for (Words *words : {&names.usedUpAtOnce, &names.poured}) {
        for (std::string &word : *words)
            word = lower(word);
    }
    liquids.finish();
    workOut.choice("amount", {"quantity times strength"});
    workOut.choice("severalInOneDay", {"total"});

    DoseRules &doses = medication.choices.doses;
    workOut.choice("doseCounts", {"until the next one is due"});
    doses.gap = workOut.wordsOrWhole("timeBetweenDoses", "worked out from the doses", 1, 366);
    doses.late = workOut.wordsOrWhole("mayBeLateBy", "half the time between doses", 0, 366);
    // Recipes from before this setting don't have it.
    if (workOut.has("weeklyLastsThroughOneMissed"))
        doses.weeklyLastsThroughOneMissed = workOut.flag("weeklyLastsThroughOneMissed");
    Block rest = workOut.block("longBreakAfter");
    doses.breakGaps = rest.whole("timesBetweenDoses", 1, 100);
    doses.breakDays = rest.whole("atLeastDays", 1, 366);
    rest.finish();
    const std::size_t unmarked = workOut.choice("daysWithoutRecord", {"unknown", "taken", "skipped"});
    medication.choices.unmarked = static_cast<Unmarked>(unmarked);
    workOut.finish();

    Block show = block.block("show");
    show.choice("as", {"medication"});
    Block yes = show.block("yes");
    yes.choice("when", {"taken"});
    yes.finish();
    if (show.choice("shade", {"taken or not taken", "each dose"}) == 1)
        medication.choices.byDose = true;
    show.finish();
    return medication;
}

template<typename T>
void put(std::optional<T> &place, T item, Block &block, const std::string &id)
{
    item.id = id;
    if (place)
        block.wrong(block.json().line(), "Two items read the same thing from the source.", "Take one of them out.");
    place = std::move(item);
}
}

const std::string &combineName(Combine combine)
{
    static const Words All{"average", "total", "first", "last", "highest", "lowest"};
    return All[static_cast<std::size_t>(combine)];
}

std::string itemName(const std::string &read)
{
    return read == "State of Mind" ? "Mood" : read;
}

std::optional<Recipe> Recipe::read(std::string_view text, std::vector<RecipeMistake> &mistakes,
                                   std::vector<RecipeSetting> *settings)
{
    mistakes.clear();
    if (text.size() > LargestFile) {
        mistakes.push_back({0, "This file is too large for a recipe.", "A recipe has at most 256 KB."});
        return std::nullopt;
    }
    int line = 0;
    const auto json = Json::read(text, &line);
    if (!json) {
        mistakes.push_back({line, "The app can't read this line.",
                            "Look here and one line above for a missing comma, quotation mark or bracket."});
        return std::nullopt;
    }
    // Nothing else can be said about a file that is made for a newer app.
    if ((*json)["recipeFormat"].toNumber() > Format) {
        mistakes.push_back({(*json)["recipeFormat"].line(), "This recipe needs a newer version of the app.",
                            "Update the app. The file stays as it is."});
        return std::nullopt;
    }

    Recipe recipe;
    Found found{mistakes, settings, {}};
    Block top(*json, "the recipe", {}, found);
    top.whole("recipeFormat", 1, Format);
    recipe.id = top.text("id");
    recipe.name = top.text("name");
    recipe.version = top.whole("version", 1, 1000000);
    if (top.has("copiedFrom")) {
        Block copied = top.block("copiedFrom");
        recipe.copiedFrom = copied.text("id");
        recipe.copiedVersion = copied.whole("version", 1, 1000000);
        copied.finish();
    }
    recipe.author = top.text("author");
    top.text("from");
    top.text("license");
    Block source = top.block("source");
    source.choice("type", {"Apple Health"});
    recipe.source = "Apple Health";
    source.choice("clock", {"where it was recorded"});
    source.finish();

    const Json &items = top.need("items");
    if (items.type() != Json::Null && (items.type() != Json::List || items.items().empty()))
        top.wrongValue("items", items, "Write a list with at least one item.");
    Words ids;
    for (const Json &item : items.items()) {
        found.item = itemName(item["bringIn"]["read"].toText());
        Block block = top.inside(item, "items");
        const std::string id = block.text("id");
        if (std::find(ids.begin(), ids.end(), id) != ids.end())
            block.wrong(item.line(), "Two items have the ID " + quoted(id) + ".", "Give each one its own.");
        ids.push_back(id);
        Block bringIn = block.block("bringIn");
        if (bringIn.has("read")) {
            const std::string read = bringIn.json()["read"].toText();
            const std::size_t what = bringIn.choice("read", {"State of Mind", "Sleep", "Steps", "Medications"});
            if (read == "State of Mind")
                put(recipe.mood, readMood(block, bringIn), block, id);
            else if (what == 1)
                put(recipe.sleep, readDaily(block, bringIn, true), block, id);
            else if (what == 2)
                put(recipe.steps, readDaily(block, bringIn, false), block, id);
            else if (what == 3)
                put(recipe.medications, readMedications(block, bringIn), block, id);
            else
                continue; // nobody knows what belongs in it
        } else {
            bringIn.need("read");
            continue;
        }
        bringIn.finish();
        block.finish();
    }

    found.item.clear();
    Block chart = top.block("chart");
    recipe.openOn = chart.words("openOn", ids);
    chart.finish();
    top.finish();

    std::stable_sort(mistakes.begin(), mistakes.end(), [](const auto &a, const auto &b) { return a.line < b.line; });
    return mistakes.empty() ? std::optional(std::move(recipe)) : std::nullopt;
}

void follow(const Recipe &recipe, DataSet &set)
{
    if (set.source == recipe.source && recipe.medications)
        set.reading.medication.doses = recipe.medications->choices.doses;
}

}
