// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Doses of a medication: taken, skipped or not recorded, and what was taken for how long.

#include "health.h"
#include "helpers.h"
#include "medication.h"
#include "yesno.h"
#include "wholeproject.h"

using namespace basset;

static Reading medication()
{
    Reading reading;
    reading.name = "Medication A";
    reading.kind = Kind::Medication;
    return reading;
}

static std::string shape(const Course &course)
{
    std::string text;
    for (const DoseSpan &span : course.spans)
        text += std::to_string(span.first.number()) + "-" + std::to_string(span.last.number()) + " " + inWords(span.amounts) + "; ";
    return text;
}

// One record for each text, `gap` days apart. An empty text is a day without a record.
static std::vector<Record> records(const std::vector<std::string> &texts, int gap = 1)
{
    std::vector<Record> list;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        if (!texts[i].empty())
            list.push_back({{Day(static_cast<int>(i) * gap), When::WholeDay}, texts[i]});
    }
    return list;
}

static void reading()
{
    const Reading plain = medication();
    const auto say = [&](const std::string &text, const Reading &how) {
        const auto dose = readDose(text, how);
        return !dose ? "?" : dose->skipped ? "skipped" : dose->amount ? inWords(Amounts{{dose->unit, *dose->amount}}) : "taken";
    };
    SAME(say("20 mg", plain), "20 mg");
    SAME(say("2.5MG", plain), "2.5 mg");
    SAME(say("50 \u00b5g", plain), "50 mcg");
    SAME(say("2 Tablets", plain), "2 tablets");
    SAME(say(" Taken", plain), "taken");
    SAME(say("yes", plain), "taken");
    SAME(say("Skipped", plain), "skipped");
    SAME(say("missed", plain), "skipped");
    SAME(say("0 mg", plain), "skipped");
    SAME(say("20", plain), "20");
    SAME(say("70 kg", plain), "?");
    SAME(say("-5 mg", plain), "?");
    SAME(say("after lunch", plain), "?");
    Reading german = medication();
    german.unit = "mg";
    german.decimalComma = true;
    SAME(say("2,5", german), "2.5 mg");
    CHECK(isClearlyDose("skipped") && isClearlyDose("20 mg") && !isClearlyDose("20") && !isClearlyDose("5 g"));
}

static void spans()
{
    Reading reading = medication();
    SAME(shape(courseOf({}, reading)), "");
    // Daily, with a change, two skipped doses and a day without a record.
    auto course = courseOf(records({"10 mg", "10 mg", "skipped", "10 mg", "", "20 mg", "skipped", "20 mg"}), reading);
    CHECK(course.isDaily());
    SAME(shape(course), "0-4 10 mg; 5-7 20 mg; ");
    SAME(course.unmarked.size(), 1u);
    CHECK(course.unmarked[0] == Day(4));
    SAME(course.days.size(), 7u);
    SAME(*course.sinceSkipped(Day(5)), 3);
    CHECK(!course.sinceSkipped(Day(1)));
    SAME(*course.sinceTaken(Day(4)), 1);
    SAME(*course.doseOn(Day(6)), 1u);
    CHECK(!course.doseOn(Day(8)));

    // Only the user can say what the day without a record was.
    reading.medication.unmarked = Unmarked::Skipped;
    course = courseOf(records({"10 mg", "", "10 mg", "10 mg", "10 mg"}), reading);
    SAME(course.unmarked.size(), 0u);
    SAME(course.days.at(Day(1)).skipped, 1);
    reading.medication.unmarked = Unmarked::Unknown;

    // Several doses are one daily total, and skipping one of them is no new dose. Neither is
    // a last day that is not over.
    std::vector<Record> twice;
    for (int day = 0; day < 4; ++day) {
        twice.push_back({{Day(day), 100}, "20 mg"});
        if (day != 3)
            twice.push_back({{Day(day), 900}, day == 1 ? "skipped" : "10 mg"});
    }
    course = courseOf(twice, reading);
    SAME(shape(course), "0-3 30 mg; ");
    SAME(course.days.at(Day(1)).skipped, 1);
    SAME(course.days.at(Day(1)).taken, 1);

    // Weekly: a dose counts for its week and the next one, and a long break ends it. No day is unmarked.
    course = courseOf(records({"5 mg", "5 mg", "skipped", "10 mg", "", "", "", "", "", "10 mg"}, 7), reading);
    SAME(course.usualGap, 7);
    SAME(shape(course), "0-20 5 mg; 21-34 10 mg; 63-76 10 mg; ");
    SAME(course.unmarked.size(), 0u);
    SAME(course.doses.size(), 2u);

    // Without amounts there is one dose, and it is not known how much.
    course = courseOf(records({"skipped", "taken", "taken"}), reading);
    SAME(shape(course), "0-2 ; ");
    // 5 comes before 10, though not in text.
    course = courseOf(records({"10 mg", "10 mg", "5 mg", "5 mg"}), reading);
    SAME(inWords(course.doses[0]), "5 mg");

    const auto days = yesDays(records({"10 mg", "skipped", "10 mg", "", "10 mg"}), reading);
    SAME(days.size(), 4u);
    CHECK(days.at(Day(0)) && !days.at(Day(1)));
}

static void kindsOfDays()
{
    const Course course = courseOf(records({"", "", "", "10 mg", "10 mg", "skipped", "20 mg", "20 mg"}, 1), medication());
    const auto places = [](const DayKinds &kinds) {
        std::string text;
        for (const auto &[day, place] : kinds.places)
            text += std::to_string(static_cast<int>(place));
        return text;
    };
    SAME(places(byDose(course, Day(0), Day(9))), "0001112233");
    SAME(byDose(course, Day(0), Day(9)).count, 4u);
    // Not before it started, not on the day of the skipped dose, and not after the last one.
    SAME(places(byTaken(course, Day(0), Day(9))), "1110010011");
    // A day without a record of a daily one is left out.
    SAME(places(byTaken(courseOf(records({"5 mg", "5 mg", "", "5 mg", "5 mg"}), medication()), Day(0), Day(4))), "0000");

    // A weekly dose still counts through one missed one. The third was two days late, the fourth was skipped,
    // and after the fifth nothing was recorded.
    std::vector<Record> weekly;
    for (const auto &[day, text] : std::vector<std::pair<int, std::string>>{{2, "5 mg"}, {9, "5 mg"}, {18, "5 mg"}, {25, "skipped"}, {32, "5 mg"}})
        weekly.push_back({{Day(day), When::WholeDay}, text});
    const Course weeks = courseOf(weekly, medication());
    SAME(weeks.usualGap, 7);
    SAME(places(byTaken(weeks, Day(0), Day(40))), "11" + std::string(39, '0'));
    SAME(yesDays(weekly, medication()).size(), 44u);
    SAME(weeks.days.at(Day(25)).skipped, 1); // the skipped one is still there
    SAME(places(bySkip(weeks, Day(24), Day(29))), "401234");
    // With another rule, one that was missed stops counting when the next one was due.
    const auto takenIn = [&places](const std::vector<std::string> &texts, int apart, int from, int to, bool strict = false) {
        Reading reading = medication();
        reading.medication.doses.weeklyLastsThroughOneMissed = !strict;
        return places(byTaken(courseOf(records(texts, apart), reading), Day(from), Day(to)));
    };
    SAME(takenIn({"5 mg", "5 mg", "", "5 mg", "5 mg"}, 7, 7, 21, true), "000000011111110");
    SAME(takenIn({"5 mg", "5 mg", "", "5 mg", "5 mg"}, 7, 7, 21), std::string(15, '0'));
    // From the second one in a row it is not taken, whether skipped or without a record.
    const std::string second = std::string(14, '0') + "1111111" + "0";
    SAME(takenIn({"5 mg", "5 mg", "skipped", "skipped", "5 mg", "5 mg"}, 7, 7, 28), second);
    SAME(takenIn({"5 mg", "5 mg", "", "", "5 mg", "5 mg"}, 7, 7, 28), second);
    // Nor before the first dose, after the last one, or when nothing was ever taken.
    SAME(takenIn({"skipped", "5 mg", "5 mg"}, 7, 0, 30), "1111111" + std::string(21, '0') + "111");
    SAME(takenIn({"skipped", "skipped", "skipped"}, 7, 0, 20), std::string(21, '1'));
    // The first dose after a missed one can be late too, by up to 3 days.
    const auto after = [&places](int day) {
        std::vector<Record> doses;
        for (const int one : {0, 7, 14, day, day + 7})
            doses.push_back({{Day(one), When::WholeDay}, "5 mg"});
        return places(byTaken(courseOf(doses, medication()), Day(26), Day(33)));
    };
    SAME(after(31), "00000000");
    SAME(after(32), "00111100");
    // One every two weeks keeps the other rule, and so does a daily one.
    SAME(takenIn({"5 mg", "5 mg", "skipped", "5 mg", "5 mg"}, 14, 27, 42), "0" "11111111111111" "0");
    SAME(takenIn({"5 mg", "5 mg", "skipped", "5 mg", "5 mg"}, 1, 0, 4), "00100");
    SAME(byTaken(Course(), Day(0), Day(9)).places.size(), 0u);
    SAME(places(bySkip(course, Day(0), Day(9))), "44012");
    SAME(places(byDaysSince(course, Day(0), Day(9))), "00100");
    SAME(byDose(Course(), Day(0), Day(9)).places.size(), 0u);
}

static void names()
{
    const auto split = [](const std::string &name) {
        const NameParts parts = splitMedicationName(name, healthRecipe().medications->names);
        return parts.name + "|" + (parts.strength ? inWords(Amounts{{parts.unit, *parts.strength}}) : "");
    };
    SAME(split("Example 20 mg Oral Tablet"), "Example|20 mg");
    SAME(split("Example Salt 2.5MG"), "Example Salt|2.5 mg");
    SAME(split("Example"), "Example|");
    SAME(split("Vitamin B 12"), "Vitamin B 12|");
    SAME(split("One 10 mg / Two 5 mg"), "One 10 mg / Two 5 mg|");
    SAME(split("One 10 mg Two 5 mg"), "One 10 mg Two 5 mg|");
    // One pen is one dose.
    SAME(split("Example 2.5 MG/0.5ML Pen"), "Example|2.5 mg");
    SAME(split("Example 2.5 mg/0.5 mL subcutaneous pen injector"), "Example|2.5 mg");
    SAME(split("Example 7.5 MG in 0.5 ML Auto-Injector"), "Example|7.5 mg");
    SAME(split("Example 40 MG / 2 ML Prefilled Syringe"), "Example|40 mg");
    SAME(split("Example 1 MG/1 ML Pen"), "Example|1 mg");
    SAME(split("0.5 ML Substance 5 MG/ML Auto-Injector [Example]"), "Example|2.5 mg");
    SAME(split("0.5 ML Substance 5 MG/ML Auto-Injector"), "Substance|2.5 mg");
    // How much was taken is not known: from a bottle, or from a pen with several doses.
    SAME(split("One 10 MG/5ML Syrup"), "One|");
    SAME(split("One 5 MG/0.5 ML Oral Suspension"), "One|");
    SAME(split("One 2 MG/3 ML Pen Injector"), "One|");
    SAME(split("3 ML Substance 0.68 MG/ML Pen Injector [One]"), "One|");
    SAME(split("One 100 MG/ML Injection"), "One|");
    SAME(split("One 90 MCG/puff Inhaler"), "One|");
    SAME(split("One 50 \u00b5g Tablet"), "One|50 mcg");
    SAME(split("20 mg"), "20 mg|"); // there has to be a name
}

static void fromHealth()
{
    HealthRecords records;
    records.today = Day(20);
    const auto at = [](int day, int hour) { return HealthRecords::Moment{(day * 24LL + hour) * 3600 * 1000, 0}; };
    records.moods = {{at(1, 9), 0.5, false}};
    records.doses = {{at(1, 8), "Example, long 20 mg Tablet", 2, false},
                     {at(1, 8), "Example, long 10 mg Tablet", 1, false},
                     {at(2, 8), "example, long 20 mg Tablet", 1, true},
                     {at(3, 8), "Other", 1, false},
                     {at(4, 8), "Other", 2, false},
                     {at(3, 8), "Weekly 2.5 MG/0.5ML Pen", 1, false},
                     {at(10, 8), "Weekly 5 MG/0.5ML Pen", 1, false},
                     {at(17, 8), "Weekly 5 MG/0.5ML Pen", 1, true}};
    FileError error;
    const auto draft = readHealth(records, healthRecipe(), error);
    SAME(error.title, "");
    CHECK(draft.check().empty());
    const auto sets = draft.dataSets();
    SAME(sets.size(), 4u);
    SAME(sets[1].reading.name, "Example, long");
    CHECK(sets[1].reading.kind == Kind::Medication);
    SAME(sets[1].records.size(), 3u);
    SAME(inWords(courseOf(sets[1].records, sets[1].reading).days.at(Day(1)).amounts), "50 mg");
    SAME(sets[1].records[2].text, "skipped");
    SAME(sets[2].records[0].text, "taken");
    SAME(sets[2].records[1].text, "2 doses");
    // An injection has another name for each strength, and is still one medication.
    SAME(sets[3].reading.name, "Weekly");
    SAME(sets[3].records.size(), 3u);
    SAME(shape(courseOf(sets[3].records, sets[3].reading)), "3-9 2.5 mg; 10-23 5 mg; ");

    // A medication can be all there is.
    records.moods.clear();
    SAME(readHealth(records, healthRecipe(), error).dataSets().size(), 3u);
}

static void files()
{
    const auto kindOf = [](const std::string &cells) {
        const auto draft = readFile("Date,Thing\n" + cells);
        return draft.readings[1].kind;
    };
    CHECK(kindOf("2025-01-01,20 mg\n2025-01-02,skipped\n") == Kind::Medication);
    CHECK(kindOf("2025-01-01,taken\n2025-01-02,\n2025-01-03,skipped\n") == Kind::Medication);
    CHECK(kindOf("2025-01-01,yes\n2025-01-02,no\n") == Kind::YesNo);
    CHECK(kindOf("2025-01-01,20\n2025-01-02,30\n") == Kind::Number);
    CHECK(kindOf("2025-01-01,5 g\n2025-01-02,5 g\n") != Kind::Medication); // sugar, perhaps
    CHECK(readFile("Date,Thing\n2025-01-01,yes\n").facts[1].fits(Kind::Medication));
    CHECK(!readFile("Date,Thing\n2025-01-01,20\n").facts[1].fits(Kind::Medication));

    auto draft = readFile("Date,Thing\n2025-01-01,20 mg\n2025-01-02,later\n");
    draft.readings[1].kind = Kind::Medication;
    const auto problems = draft.check();
    SAME(problems.size(), 1u);
    SAME(problems[0].title.find("later"), std::string::npos); // the log never has values
}

static void saving()
{
    Reading reading = medication();
    reading.medication.byDose = false;
    reading.medication.unmarked = Unmarked::Taken;
    Project project{"p", "Mine", "", "", {{"d", reading, {}, {}, records({"20 mg", "skipped"}), {}}}, {}, {}, false, {}};
    const std::string text = writeProject(project);
    auto loaded = readProject(text);
    CHECK(loaded.has_value());
    SAME(writeProject(*loaded), text);
    CHECK(loaded->dataSets[0].reading.kind == Kind::Medication);
    CHECK(loaded->dataSets[0].reading.medication.byDose == false);
    CHECK(loaded->dataSets[0].reading.medication.unmarked == Unmarked::Taken);
    // The choices are still there after it was something else for a while.
    loaded->dataSets[0].reading.kind = Kind::Category;
    loaded = readProject(writeProject(*loaded));
    CHECK(loaded->dataSets[0].reading.kind == Kind::Category);
    CHECK(loaded->dataSets[0].reading.medication.byDose == false);

    const auto kept = readProject(R"({"format":1,"id":"p","dataSets":[{"id":"d","kind":"medication","combine":"last",)"
                                    R"("records":[],"unmarked":"half"}]})");
    CHECK(kept.has_value());
    const Json again = (*Json::read(writeProject(*kept)))["dataSets"].at(0);
    SAME(again["unmarked"].toText(), "half");
    CHECK(kept->dataSets[0].reading.kind == Kind::Medication);
}

int main()
{
    reading();
    spans();
    kindsOfDays();
    names();
    fromHealth();
    files();
    saving();
    return report();
}
