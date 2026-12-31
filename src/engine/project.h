// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "cities.h"
#include "weather.h"

namespace basset {

struct DataSet
{
    std::string id;
    Reading reading;
    std::string source; // the name of the file it came from
    std::string column; // what the file called it; empty in older projects
    std::vector<Record> records; // in order of time
    // Values that an import replaced, oldest replacement first. They are not shown,
    // but nothing the user had is ever thrown away.
    std::vector<Record> replaced;
    Json others = {}; // what a newer app saved about it
};

// A project holds related data sets and opens on its main measure.
struct Project
{
    std::string id;
    std::string name;
    std::string mainSet; // the id of the data set that the chart opens on
    std::string created; // date and time, for putting projects in order
    std::vector<DataSet> dataSets;
    std::optional<City> city; // where the user is, for daylight and weather
    std::vector<Layer> layers = {}; // on the chart, from top to bottom
    bool mayAskNasa = false; // whether the user agreed to look up weather
    std::vector<Weather> weather = {}; // looked up so far, one for each place
    std::string description = {}; // in the user's own words
    std::vector<Json> savedLayers = {}; // as in the file, also those of a newer app
    Json others = {}; // what else a newer app saved

    bool shows(Layer layer) const;
    // From the first record to the last one, in any of the data sets.
    std::optional<DayRange> recordedDays() const;

    // The chosen one, or the first mood, or the first that can be charted. Null if
    // there is none.
    const DataSet *mainMeasure() const;

    // The text of a project's file, and back. Nothing if the text is damaged or
    // comes from a newer app that this one could misread. What this app does not
    // know but can leave alone is kept, and written back as it was.
    std::string write() const;
    static std::optional<Project> read(std::string_view text);
};

}
