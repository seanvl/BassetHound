// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "cities.h"
#include "weather.h"

#include <variant>

namespace basset {

// The ways to show the chart: as it was measured, as yes or no, or in the user's own groups
// of moods.
enum class View { OverTime, YesNo, Groups };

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
    // When the records were made that a health app has as the mood of a whole day, not of a
    // moment. All of them count the same.
    std::vector<When> aboutDay = {};
    Json others = {}; // what a newer app saved about it
};

// How to draw it on its own scale. A mood or number that was only ever logged as yes or no
// has no place there, so it is drawn as that.
Reading chartReading(const DataSet &set);
// The same for a layer, which is a yes or no when the user wants to see it that way.
Reading layerReading(const DataSet &set);

// What can go on the chart with the main measure: something the app looks up, or the
// id of one of the project's data sets.
using ChartItem = std::variant<Layer, std::string>;

// The word for it in a project's file and in the screens' code, and back.
std::string itemKey(const ChartItem &item);
std::optional<ChartItem> itemFromKey(std::string_view key);
bool isWeather(const ChartItem &item);

// A project holds related data sets and opens on its main measure.
struct Project
{
    std::string id;
    std::string name;
    std::string mainSet; // the id of the data set that the chart opens on
    std::string created; // date and time, for putting projects in order
    std::vector<DataSet> dataSets;
    std::optional<City> city; // where the user is, for daylight and weather
    std::vector<ChartItem> layers = {}; // on the chart, from top to bottom
    bool mayAskNasa = false; // whether the user agreed to look up weather
    std::vector<Weather> weather = {}; // looked up so far, one for each place
    std::string description = {}; // in the user's own words
    std::vector<Json> savedLayers = {}; // as in the file, also those of a newer app
    Json others = {}; // what else a newer app saved
    bool showDots = false; // a dot for each day of the main measure, behind its line
    // How the chart is shown. If the user has not chosen, that depends on the main measure.
    std::optional<View> view = {};
    std::map<Layer, YesRule> yesRules = {}; // for what the app looks up, in NASA's units
    std::vector<std::pair<std::string, Json>> otherRules = {}; // for the layers of a newer app

    // The view that fits the main measure now, whatever was chosen for an earlier one.
    View shownView() const;
    bool opensAsYesNo() const { return shownView() == View::YesNo; }

    // Whether it is among the layers, also when canShow() says no for now.
    bool shows(const ChartItem &item) const;
    // Whether it is something to draw under the main measure. Notes are not, nor is
    // the main measure itself. Layers that can't be shown stay in the list, and come
    // back when that changes.
    bool canShow(const ChartItem &item) const;
    // The layers to draw, from top to bottom.
    std::vector<ChartItem> shownLayers() const;
    const DataSet *find(std::string_view dataSet) const; // by its id, or null
    // From the first record to the last one, in any of the data sets.
    std::optional<DayRange> recordedDays() const;

    // The chosen one, or else the first mood, number or yes or no, in that order. Null
    // if there is none.
    const DataSet *mainMeasure() const;

    // The text of a project's file, and back. Nothing if the text is damaged or
    // comes from a newer app that this one could misread. What this app does not
    // know but can leave alone is kept, and written back as it was.
    std::string write() const;
    static std::optional<Project> read(std::string_view text);
};

}
