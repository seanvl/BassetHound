// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Whether two data sets go together, checked against other software.

#include "helpers.h"
#include "daylight.h"
#include "link.h"
#include "series.h"
#include "words.h"

using namespace basset;

// The expected figures come from SciPy 1.x, and have to agree to far more than
// the 4 decimal places that the requirements ask for.
static void correlations()
{
    std::vector<double> x;
    std::vector<double> y;
    for (int i = 0; i < 40; ++i) {
        x.push_back((i * 37) % 23 + 0.1 * i);
        y.push_back((i * 17) % 11 + 0.3 * x.back());
    }
    NEAR(*pearson(pairsOf(x, y)), 0.6165872171654844, 1e-12);
    NEAR(*spearman(pairsOf(x, y)), 0.6112570356472796, 1e-12);

    const auto ties = pairsOf({1, 2, 2, 3, 5, 5, 5, 9}, {2, 1, 4, 4, 6, 5, 9, 7});
    NEAR(*pearson(ties), 0.7487594622209764, 1e-12);
    NEAR(*spearman(ties), 0.8706358081229184, 1e-12);

    NEAR(*pearson(pairsOf({1, 2, 3}, {6, 4, 2})), -1.0, 1e-12);
    CHECK(!pearson(pairsOf({1, 2}, {1, 2}))); // too few
    CHECK(!pearson(pairsOf({1, 2, 3}, {0.1, 0.1, 0.1}))); // never changes
    CHECK(!spearman(pairsOf({4, 4, 4}, {1, 2, 3})));
    CHECK(!pearson({}));
}

static void matching()
{
    const DailyValues a{{Day(1), 1}, {Day(2), 2}, {Day(4), 4}, {Day(9), 9}};
    const DailyValues b{{Day(1), 10}, {Day(3), 30}, {Day(4), 40}};
    auto matched = match(a, b, Day(1), Day(5));
    SAME(matched.pairs.size(), 2u); // a gap in either set is left out, never filled
    SAME(matched.leftOut, 3);
    SAME(matched.pairs[1].second, 40.0);

    matched = match(a, b, Day(1), Day(5), 1); // against the day before
    SAME(matched.pairs.size(), 2u);
    SAME(matched.pairs[0].first, 2.0);
    SAME(matched.pairs[0].second, 10.0);
    SAME(matched.pairs[1].first, 4.0);
    SAME(matched.pairs[1].second, 30.0);
}

static void answers()
{
    std::vector<double> days;
    std::vector<double> follows;
    std::vector<double> unrelated;
    for (int i = 0; i < 100; ++i) {
        days.push_back((i * 31) % 97);
        follows.push_back(days.back() + (i * 37) % 23);
        unrelated.push_back((i * 37) % 23);
    }
    const auto verdict = [](const std::vector<Pair> &pairs) { return answer(pairs); };
    CHECK(verdict(pairsOf(days, follows)).verdict == Verdict::StrongLink);
    CHECK(verdict(pairsOf(days, unrelated)).verdict == Verdict::NoClearLink);
    days.resize(12);
    const auto few = verdict(pairsOf(days, days));
    CHECK(few.verdict == Verdict::NotEnoughData); // however strong it looks
    SAME(few.moreNeeded, 18);
    NEAR(*few.correlation, 1.0, 1e-12); // the figure is still there
    const auto none = verdict(pairsOf(std::vector<double>(40, 5.0), std::vector<double>(40, 1.0)));
    CHECK(none.verdict == Verdict::NotEnoughData);
    CHECK(!none.correlation);

    const auto groups = thirds(pairsOf({1, 2, 3, 4, 5, 6}, {10, 20, 30, 40, 50, 60}));
    SAME(groups[0].average, 1.5);
    SAME(groups[1].average, 3.5);
    SAME(groups[2].average, 5.5);
    SAME(groups[2].days, 2);
}

// Made-up days without any link between the two, or with a real one. The generator is
// written out because the ones in the standard library differ between systems.
static void slowChanges()
{
    unsigned state = 7;
    const auto noise = [&state] {
        double sum = 0;
        for (int i = 0; i < 12; ++i) {
            state = state * 1664525u + 1013904223u;
            sum += (state >> 8) / 16777216.0;
        }
        return sum - 6; // close to a normal distribution
    };
    constexpr int Tries = 200;
    constexpr int Days = 90;
    const auto links = [&](int days, auto make) {
        int found = 0;
        for (int i = 0; i < Tries; ++i) {
            const auto [x, y] = make(days);
            const Verdict verdict = answer(pairsOf(x, y)).verdict;
            found += verdict == Verdict::Link || verdict == Verdict::StrongLink;
        }
        return 100 * found / Tries; // percent
    };
    using Two = std::pair<std::vector<double>, std::vector<double>>;
    const auto drifting = [&](int days) {
        std::vector<double> values;
        double value = 0;
        for (int i = -100; i < days; ++i) {
            value = 0.9 * value + noise();
            if (i >= 0)
                values.push_back(value);
        }
        return values;
    };
    const auto rising = [&](int days) {
        std::vector<double> values;
        for (int i = 0; i < days; ++i)
            values.push_back(3.0 * i / days + noise());
        return values;
    };
    const int independent = links(Days, [&](int days) {
        Two two;
        for (int i = 0; i < days; ++i) {
            two.first.push_back(noise());
            two.second.push_back(noise());
        }
        return two;
    });
    const int drift = links(Days, [&](int days) { return Two(drifting(days), drifting(days)); });
    const int trend = links(Days, [&](int days) { return Two(rising(days), rising(days)); });
    // What really goes together is still found, also with something as slow as daylight.
    const int real = links(Days, [&](int days) {
        Two two{drifting(days), {}};
        for (const double value : two.first)
            two.second.push_back(0.5 * value + noise());
        return two;
    });
    const int seasons = links(365, [&](int days) {
        Two two;
        for (int i = 0; i < days; ++i) {
            two.first.push_back(std::sin(i * 6.283 / 365));
            two.second.push_back(two.first.back() + noise());
        }
        return two;
    });
    std::cout << "Links in made-up days: " << independent << "% independent, " << drift << "% drifting, " << trend
              << "% rising, " << real << "% real, " << seasons << "% real with the seasons\n";
    CHECK(independent <= 3);
    CHECK(drift <= 4);
    CHECK(trend <= 4);
    CHECK(real >= 90);
    CHECK(seasons >= 90);

    // It is said, and not hidden, when two things only drifted together.
    std::vector<double> up;
    std::vector<double> alsoUp;
    for (int i = 0; i < Days; ++i) {
        up.push_back(i + i % 3);
        alsoUp.push_back(i + (i * 7) % 5);
    }
    CHECK(answer(pairsOf(up, alsoUp)).verdict == Verdict::MayBeChance);
}

// Categories: the same test as for numbers, with more room for chance.
static void categories()
{
    std::vector<double> values;
    std::vector<double> rooms;
    std::vector<double> halvesOnly;
    for (int i = 0; i < 90; ++i) {
        rooms.push_back(i % 3);
        halvesOnly.push_back(i % 2);
        values.push_back((i % 3 == 1 ? 10 : 5) + (i * 7) % 4);
    }
    const auto pairs = pairsOf(values, rooms);
    const auto groups = byCategory(pairs, 4);
    SAME(groups[1].days, 30);
    SAME(groups[3].days, 0);
    CHECK(groups[1].average > groups[0].average + 4);
    CHECK(answer(pairs, groups).verdict == Verdict::StrongLink);

    // With two categories it is Pearson's figure without the sign.
    const auto two = pairsOf(values, halvesOnly);
    NEAR(*correlationRatio(two, byCategory(two, 2)), std::abs(*pearson(two)), 1e-12);

    // A new word every day explains everything and means nothing.
    std::vector<double> each;
    for (int i = 0; i < 90; ++i)
        each.push_back(i);
    const auto unique = pairsOf(values, each);
    const auto ratio = correlationRatio(unique, byCategory(unique, 90));
    NEAR(*ratio, 1.0, 1e-12);
    CHECK(answer(unique, byCategory(unique, 90)).verdict == Verdict::NoClearLink);

    const std::vector<double> flat(90, 0.0);
    CHECK(!correlationRatio(pairsOf(values, flat), byCategory(pairsOf(values, flat), 1)));

    std::vector<std::string> words;
    const auto daily = dailyWords({{{Day(1)}, "Home"}, {{Day(2)}, " "}, {{Day(3)}, "Away"}, {{Day(3)}, " Home "}}, words);
    SAME(words.size(), std::size_t(2));
    SAME(daily.size(), std::size_t(2)); // a blank is not a word
    SAME(daily.at(Day(3)), 0.0); // the last one of the day
}

static void series()
{
    const auto made = Series::from({{Day(10), 0.0}, {Day(11), 0.3}, {Day(13), 0.9}});
    SAME(made.values.size(), 4u);
    CHECK(!made.values[2]); // a gap stays a gap
    NEAR(*made.average(), 0.4, 1e-12);
    const auto trend = made.movingAverage(1);
    NEAR(*trend.values[0], 0.15, 1e-12);
    CHECK(!trend.values[2]);
    NEAR(*trend.values[3], 0.9, 1e-12);
    SAME(made.last(2).firstDay.number(), 12);
    SAME(made.last(2).values.size(), 2u);
    SAME(made.last(99).values.size(), 4u);
    SAME(made.usualGap(), 2);
    SAME(Series::from({{Day(1), 1.0}, {Day(8), 1.0}, {Day(15), 1.0}}).usualGap(), 7);
    SAME(Series().usualGap(), 1);
    CHECK(!Series().average());
    SAME(Series().last(5).values.size(), 0u);
}

static void words()
{
    Reading mood;
    mood.kind = Kind::Mood;
    Reading steps;
    steps.name = "Steps";
    const auto say = [](Verdict verdict, double figure, const Reading &measure) {
        return inWords({verdict, figure, 100, 0}, measure, wordsFor(Layer::Daylight));
    };
    SAME(say(Verdict::Link, 0.4, mood).sentence, "Longer days went with a better mood.");
    SAME(say(Verdict::Link, -0.4, mood).sentence, "Shorter days went with a better mood.");
    SAME(say(Verdict::StrongLink, 0.7, steps).verdict, "There is a strong link");
    SAME(say(Verdict::StrongLink, 0.7, steps).sentence, "Longer days went with higher Steps.");
    SAME(say(Verdict::MayBeChance, 0.7, steps).sentence, "Longer days went with higher Steps, but that could be chance.");
    SAME(say(Verdict::NoClearLink, 0.1, mood).sentence, "No clear link between daylight and your mood.");
    const auto few = inWords({Verdict::NotEnoughData, 0.9, 12, 18}, mood, wordsFor(Layer::Daylight));
    SAME(few.verdict, "Not enough data");
    CHECK(few.more.find("About 18 more") != std::string::npos);
    SAME(inWords({Verdict::Link, -0.4, 100, 0}, steps, wordsFor(Layer::Rain)).sentence,
         "Drier days went with higher Steps.");
    const auto data = [&](Kind kind, double figure, const std::string &category = {}) {
        Reading reading;
        reading.name = "noise";
        reading.kind = kind;
        return inWords({Verdict::Link, figure, 100, 0}, mood, wordsFor(reading, category)).sentence;
    };
    SAME(data(Kind::Number, -0.4), "Days with lower noise went with a better mood.");
    SAME(data(Kind::YesNo, 0.4), "Days when noise was yes went with a better mood.");
    SAME(data(Kind::Category, 0.4, "Front"), "Days when noise was Front went with a better mood.");
    for (const Layer layer : AllLayers)
        CHECK(layer == Layer::Daylight || wordsFor(layer).name != "daylight");
    const auto flat = inWords({Verdict::NotEnoughData, {}, 40, 0}, mood, wordsFor(Layer::Daylight));
    CHECK(flat.sentence.find("Nothing changed") != std::string::npos);
}

// The first test that the requirements agree on (D1): mood against daylight, on
// made-up data that has a real link in it.
static void moodAgainstDaylight()
{
    std::ifstream file(SAMPLES "mood-and-sleep.csv", std::ios::binary);
    FileError error;
    const auto sets = ImportDraft::read(std::string(std::istreambuf_iterator<char>(file), {}), error).dataSets();
    SAME(error.title, "");
    const auto mood = daily(sets[0].records, sets[0].reading);
    const Day first = mood.begin()->first;
    const Day last = mood.rbegin()->first;
    const auto matched = match(mood, daylightHours(first, last, {59.91, 10.75}), first, last);
    SAME(matched.pairs.size(), mood.size());
    SAME(int(matched.pairs.size()) + matched.leftOut, last.number() - first.number() + 1);
    const auto result = answer(matched.pairs);
    CHECK(result.verdict == Verdict::Link || result.verdict == Verdict::StrongLink);
    CHECK(*result.correlation > 0);
    const auto groups = thirds(matched.pairs);
    CHECK(groups[2].average > groups[0].average);
    std::cout << "Mood against daylight: " << *result.correlation << " over " << result.days << " days\n";
}

int main()
{
    correlations();
    matching();
    answers();
    slowChanges();
    categories();
    series();
    words();
    moodAgainstDaylight();
    return report();
}
