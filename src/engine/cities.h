// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "daylight.h"
#include "json.h"

#include <string>
#include <string_view>
#include <vector>

namespace basset {

struct City
{
    std::string name; // with its state and country, such as "Portland, Oregon, United States"
    Place place;
    Json others = {}; // what a newer app saved about it
};

// A list of cities to search, largest first. Each line of the text holds a name,
// a state or nothing, a country, a latitude and a longitude, with tabs between.
class Cities
{
public:
    explicit Cities(std::string_view text);

    std::size_t size() const { return m_cities.size(); }
    // The largest cities whose name starts with the words typed, then those that
    // only have them somewhere else. Accents and capitals don't matter.
    std::vector<City> find(std::string_view typed, std::size_t most) const;

private:
    std::vector<City> m_cities;
    std::vector<std::string> m_folded; // the names as they are searched
};

// Small letters without accents: "Malmö" becomes "malmo".
std::string folded(std::string_view text);

}
