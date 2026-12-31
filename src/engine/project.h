// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "cities.h"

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
};

// A project holds related data sets and opens on its main measure.
struct Project
{
    std::string id;
    std::string name;
    std::string mainSet; // the id of the data set that the chart opens on
    std::string created; // date and time, for putting projects in order
    std::vector<DataSet> dataSets;
    std::optional<City> city; // where the user is, for daylight
    bool showsDaylight = false; // only with a city

    // The chosen one, or the first mood, or the first that can be charted. Null if
    // there is none.
    const DataSet *mainMeasure() const;

    // The text of a project's file, and back. Nothing if the text is damaged or
    // comes from a newer app that this one could misread.
    std::string write() const;
    static std::optional<Project> read(std::string_view text);
};

}
