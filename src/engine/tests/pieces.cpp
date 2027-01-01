// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "pieces.h"

#include "health.h"
#include "helpers.h"

using namespace basset;

namespace {
constexpr std::int64_t Hour = 60 * 60 * 1000;

Piece piece(int day, double from, double to, const std::string &value, std::int64_t id = 0)
{
    const auto at = [day](double hour) { return static_cast<std::int64_t>((day * 24 + hour) * static_cast<double>(Hour)); };
    return {at(from), at(to), 0, value, id};
}

// "gone ids; starts of the new ones, in hours"
std::string changes(const std::vector<Piece> &before, const std::vector<Piece> &now)
{
    const PieceChanges found = comparePieces(before, now);
    std::string text;
    for (const std::int64_t id : found.gone)
        text += std::to_string(id) + " ";
    text += ";";
    for (const Piece &added : found.added)
        text += " " + std::to_string(added.start / Hour) + "/" + added.value;
    return text;
}

void compares()
{
    const std::vector<Piece> night{piece(1, 23, 25, "core", 1), piece(1, 25, 31, "deep", 2)};
    SAME(changes({}, night), "; 47/core 49/deep");
    SAME(changes(night, night), ";");
    SAME(changes(night, {}), ";");
    // The next night is added, and the source no longer having the first one changes nothing.
    SAME(changes(night, {piece(2, 23, 31, "deep")}), "; 71/deep");
    // The same night, worked out anew.
    SAME(changes(night, {piece(1, 22, 31, "deep")}), "1 2 ; 46/deep");
    SAME(changes(night, {night[0], piece(1, 25, 30, "deep")}), "2 ; 49/deep");
    // Two devices with the very same.
    SAME(changes({night[0]}, {night[0], night[0]}), "; 47/core");
    // After a trip the clock is another one, and the night is not.
    Piece elsewhere = night[0];
    elsewhere.zone = 480;
    SAME(changes({night[0]}, {elsewhere}), ";");
}

void fromHealth()
{
    HealthRecords records;
    records.today = Day(3);
    const auto at = [](int day, int hour) { return HealthRecords::Moment{(day * 24LL + hour) * Hour, 60}; };
    records.sleep = {{at(1, 21), at(1, 23), "in bed"}, {at(1, 22), at(1, 23), "deep"}, {at(2, 23), at(3, 5), "core"}};
    records.stepHours = {{at(1, 8), 100.5}, {at(1, 9), 0}, {at(3, 1), 20}};
    const auto pieces = piecesOf(records);
    SAME(pieces.size(), 2u);
    SAME(pieces.at("Sleep").size(), 2u); // 23 in UTC is past midnight there, so that one is of today
    SAME(pieces.at("Sleep")[0].value, "in bed");
    SAME(pieces.at("Steps").size(), 1u);
    SAME(pieces.at("Steps")[0].value, "100.5");
    SAME(pieces.at("Steps")[0].end - pieces.at("Steps")[0].start, Hour);
    SAME(Piece({-1, 0, 0, ""}).day().number(), -1);
}

// What counts as sleep is up to the recipe.
void stages()
{
    HealthRecords records;
    records.today = Day(3);
    const auto at = [](int day, int hour) { return HealthRecords::Moment{(day * 24LL + hour) * Hour, 0}; };
    records.sleep = {{at(1, 20), at(2, 6), "in bed"}, {at(1, 22), at(2, 2), "core"}, {at(2, 2), at(2, 3), "awake"}};
    const auto hours = [&](const std::vector<std::string> &leaveOut) {
        Recipe recipe = healthRecipe();
        recipe.sleep->leaveOut = leaveOut;
        FileError error;
        return readHealth(records, recipe, error).dataSets()[0].records[0].text;
    };
    SAME(hours(healthRecipe().sleep->leaveOut), "4");
    SAME(hours({"in bed"}), "5");
    SAME(hours({}), "10");
}
}

int main()
{
    compares();
    fromHealth();
    stages();
    return report();
}
