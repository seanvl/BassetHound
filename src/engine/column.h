// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "dates.h"
#include "json.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace basset {

// What a column of values is.
enum class Kind { Mood, Number, YesNo, Category, Note, LeaveOut, Medication };

// How several values on one day become one.
enum class Combine { Average, Total, First, Last, Highest, Lowest };

// How a value is logged by hand, where the kind alone does not say: with the seven
// named levels of mood, by picking a number from the lowest to the highest, with a yes or
// no, by counting one at a time, or as spans of dates (see spans.h).
enum class Entry { Plain, Levels, Scale, YesNo, Count, Span };

// What counts as yes when something is reduced to yes or no for each day. It never
// changes a value. What is not set here, the app suggests.
struct YesRule
{
    // For numbers, yes starts here. For mood it is one of the levels, from -3 to 3.
    std::optional<double> from;
    bool below = false; // yes is this or less, instead of this or more
    std::vector<std::string> words; // the categories that count as yes
    std::string yes; // the user's own names for yes and no
    std::string no;
    Json others = {}; // what a newer app saved about it

    bool isEmpty() const;
    // Whether a number counts as yes. It needs `from`.
    bool allows(double value) const { return below ? value <= *from : value >= *from; }
};

// What the days without a record were, for a medication that is taken every day. For something
// that is counted or a yes or no, Skipped says that there was none.
enum class Unmarked { Unknown, Taken, Skipped };

// How long a dose counts, which is until the next one is due.
struct DoseRules
{
    std::optional<int> gap = {}; // days from one dose to the next; usually worked out from them
    std::optional<int> late = {}; // days the next one may be late; usually half of the gap
    // Whether one that is taken about once a week still counts through one missed dose, and not
    // through the second in a row.
    bool weeklyLastsThroughOneMissed = true;
    // A longer time without any record is a break, and not many missed doses.
    int breakGaps = 3;
    int breakDays = 7; // at least
};

// What counts as after a dose, see afterdose.h.
struct AfterChoices
{
    static constexpr int MorningFrom = 4; // before that it is still the night
    int hours = 12; // so long after a dose, a mood still goes with it
    int morningUntil = 12; // the hour when a dose is no morning dose any more

    // Whether the app can follow them. Others come from a newer app, or a damaged file.
    static bool isHours(double hours) { return hours >= 1 && hours <= 48 && hours == static_cast<int>(hours); }
    static bool isMorningUntil(double hour) { return hour > MorningFrom && hour <= 23 && hour == static_cast<int>(hour); }
};

// What the source says about when a medication is due. Empty for one that never said.
struct DosePlan
{
    std::vector<Day> due = {}; // with a planned dose, in order, whether or not it was marked
    bool asNeeded = false; // some doses were taken without a plan, because they were needed
    bool archived = false; // put away in the source. Its records stay.

    bool operator==(const DosePlan &other) const
    {
        return due == other.due && asNeeded == other.asNeeded && archived == other.archived;
    }
};

// How a medication is shown.
struct MedicationChoices
{
    // Whether the chart shows each dose apart, and not only taken or not. Nothing until the
    // user chose, and then it is taken or not.
    std::optional<bool> byDose = {};
    Unmarked unmarked = Unmarked::Unknown;
    AfterChoices after = {};
    DoseRules doses = {}; // from the recipe of its source, and not saved with the data
    DosePlan plan = {}; // a fact about the data, not a choice. It is the same in every project.
};

// Moods that the user puts together under a name of their own. It starts at one of the
// levels, from -3 to 3, and goes up to where the next group starts.
struct MoodGroup
{
    std::string name;
    int from = -3;
    Json others = {}; // what a newer app saved about it
};

// The choices that say how a data set is read and shown. They can change at any
// time, because the records keep the values as they were written.
struct Reading
{
    std::string name;
    std::string unit;
    Kind kind = Kind::Number;
    std::optional<Kind> keptKind = {}; // for what is left out: what to go back to
    Combine combine = Combine::Average;
    double low = -1; // the number that means Very Unpleasant
    double high = 1; // the number that means Very Pleasant
    bool decimalComma = false; // 7,5 means seven and a half
    Entry entry = Entry::Plain;
    // Whether a mood or a number is shown as yes or no. That is only a way to look at it:
    // `kind` stays what the records are, and so do the records.
    bool asYesNo = false;
    // For a yes or no made by asAnswers(), what numbers among the records are. One made by
    // measureReading() says here what it was made from.
    std::optional<Kind> detail = {};
    YesRule yes = {};
    MedicationChoices medication = {};
    // The user's own groups of moods, from the best to the worst. Empty until they make any.
    std::vector<MoodGroup> groups = {};

    bool canBeCharted() const { return kind == Kind::Mood || kind == Kind::Number; }
    // Whether the chart can open on it when the user did not choose. The one with the lowest
    // rank comes first.
    bool canBeMain() const { return canBeCharted() || (kind == Kind::YesNo && entry != Entry::Span); }
    // Whether the user can say that it did not happen on days without a record. Nobody weighs
    // nothing, so that is for what is counted and for a yes or no.
    bool canBeNone() const
    {
        const bool isCount = entry == Entry::Count;
        return (kind == Kind::Number && isCount)
            || (kind == Kind::YesNo && entry != Entry::Span && (!detail || (detail == Kind::Number && isCount)));
    }
    int mainRank() const { return kind == Kind::Mood ? 0 : kind == Kind::Number ? 1 : canBeMain() ? 2 : 3; }
    // Whether the user can choose it for that. Everything that says something about a day fits.
    bool canBeChosen() const { return kind != Kind::Note && kind != Kind::LeaveOut; }
    // Whether it is about mood, also while that is only a yes or no.
    bool isAboutMood() const { return kind == Kind::Mood || (kind == Kind::YesNo && detail == Kind::Mood); }

    // The same as moods, also when it is shown as a yes or no.
    Reading asMood() const;
    // The same as a yes or no. For daily figures with a cutoff, use yesDays() instead.
    Reading asAnswers() const;

    // Where things are counted, a dose that was taken is one, and a skipped one is none.
    std::optional<double> number(std::string_view text) const;
    // Mood from -1 to 1, from a level name or a number on the scale.
    std::optional<double> mood(std::string_view text) const;
    // The number for a value, or nothing if it does not fit the kind. Yes is 1
    // and no is 0.
    std::optional<double> value(std::string_view text) const;
};

std::optional<bool> readYesNo(std::string_view text);
// The same for words alone, without 1 and 0.
std::optional<bool> readYesNoWord(std::string_view text);

// The seven named levels, from -3 (Very Unpleasant) to 3 (Very Pleasant).
std::optional<int> moodLevelFromName(std::string_view name);
int moodLevel(double mood);
// The level to compare with where yes starts. Anything above 0 is above Neutral there,
// also when it is so little that Neutral is the nearest name.
int moodAnswerLevel(double mood);
std::string_view moodLevelName(int level);

// What the values of a column look like. The first guess is made from this.
struct ColumnFacts
{
    int filled = 0;
    int numbers = 0;
    int levels = 0; // names of moods, such as "Slightly Pleasant"
    int yesNos = 0;
    int doses = 0; // that can be read as a dose, also plain numbers
    int clearDoses = 0; // such as "20 mg" or "skipped"
    bool wholeNumbers = true;
    double lowest = 0;
    double highest = 0;
    int distinct = 0; // stops counting at 21
    std::vector<std::string> samples; // the first few different values

    // Whether most of the values make sense as this kind.
    bool fits(Kind kind) const;
};

ColumnFacts lookAt(const std::vector<std::string_view> &values, const Reading &reading);

// Splits a name such as "Weight (kg)" into a name and a unit.
void takeUnitFromName(Reading &reading);

// Fixed rules: what the column's name and values suggest it is.
void guess(Reading &reading, const ColumnFacts &facts);

// The ways to combine that make sense for a reading. Two moods or two ratings are never
// added up, and a yes and a no have no average.
std::vector<Combine> combineChoices(const Reading &reading);
// The way that is used: the one in the reading, or the nearest that makes sense. For a yes
// or no that is the last answer. Where no answer has a time of day, one yes is enough.
Combine combineOf(const Reading &reading);
// Whether several of them on one day add up, such as cups of coffee, or not, such as
// weight. Nothing when the name and the unit don't say.
std::optional<bool> addsUp(const Reading &reading);

// For a record that the user logged here and that the health app gets too. It knows the record
// by `id`, and takes one with a higher version in place of the one it has.
struct HealthLink
{
    std::string id;
    int version = 1;
    int offset = 0; // minutes ahead of UTC where the user was, because the health app needs a moment
    bool saved = false; // whether the health app has this version
};

struct Record
{
    When when;
    std::string text;
    bool here = false; // logged by hand in data that came from somewhere else
    std::int64_t id = 0; // which one it is in My data, or 0 while it is not saved
    std::optional<HealthLink> health = {};
};

// One value for each day that has any. A day without a record is not in it, and
// is never treated as zero, unless the user said so. See Reading::canBeNone().
using DailyValues = std::map<Day, double>;

// Several values on one day, in order of time, as one.
double combined(const std::vector<double> &values, Combine how);
// When a scale is shown as a yes or no, the figures of a day are combined first, and what
// counts is whether the result is a yes.
DailyValues daily(const std::vector<Record> &records, const Reading &reading);

// One yes or no for all the answers of a day, which are in order of time.
bool combinedAnswer(const std::vector<std::pair<When, bool>> &answers, Combine how);

// The same for a category, where each word gets a number: its place in `words`. The
// last word of a day counts, and words are in the order they were first used.
DailyValues dailyWords(const std::vector<Record> &records, std::vector<std::string> &words);

}
