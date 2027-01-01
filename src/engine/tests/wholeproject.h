// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "project.h"

// A project with all its data as one text, which is easier to write by hand than a
// database. Only the tests use it. The app saves projects with src/app/projectstore.h.

inline basset::Json recordsJson(const std::vector<basset::Record> &records)
{
    basset::Json list = basset::Json::list();
    for (const basset::Record &record : records) {
        basset::Json one = basset::Json::list();
        one.add(record.when.toString());
        one.add(record.text);
        if (record.here)
            one.add("here");
        list.add(std::move(one));
    }
    return list;
}

inline std::string writeProject(const basset::Project &project)
{
    basset::Json json = project.settings();
    json.set("id", project.id);
    json.set("name", project.name);
    basset::Json sets = basset::Json::list();
    for (const basset::DataSet &set : project.dataSets) {
        basset::Json one = useOf(set);
        one.addMissing(factsOf(set));
        one.set("id", set.id);
        one.set("name", set.reading.name);
        one.set("source", set.source);
        one.set("records", recordsJson(set.records));
        if (!set.replaced.empty())
            one.set("replaced", recordsJson(set.replaced));
        basset::Json times = basset::Json::list();
        for (const basset::When &when : set.aboutDay)
            times.add(when.toString());
        if (!set.aboutDay.empty())
            one.set("aboutDay", std::move(times));
        sets.add(std::move(one));
    }
    json.set("dataSets", std::move(sets));
    return json.write();
}

inline std::vector<basset::Record> recordsFrom(const basset::Json &json)
{
    std::vector<basset::Record> records;
    for (const basset::Json &one : json.items())
        records.push_back({readWhen(one.at(0).toText(), basset::DateOrder::MonthFirst).when, one.at(1).toText(),
                           one.items().size() > 2});
    return records;
}

inline std::optional<basset::Project> readProject(std::string_view text)
{
    using basset::Json;
    const auto json = Json::read(text);
    if (!json)
        return std::nullopt;
    auto project = basset::Project::from((*json)["id"].toText(), (*json)["name"].toText(),
                                         json->except({"format", "id", "name", "dataSets"}));
    for (const Json &one : project ? (*json)["dataSets"].items() : std::vector<Json>()) {
        basset::DataSet set;
        set.id = one["id"].toText();
        set.reading.name = one["name"].toText();
        set.source = one["source"].toText();
        const Json said = one.except({"id", "name", "source", "records", "replaced", "aboutDay"});
        if (!readFacts(set, said.except({"asYesNo", "yes", "groups", "byDose", "leftOut", "hoursAfterDose", "morningUntil"})))
            return std::nullopt;
        readUse(set, said.except({"unit", "kind", "low", "high", "decimalComma", "entry", "column", "unmarked"}));
        set.records = recordsFrom(one["records"]);
        set.replaced = recordsFrom(one["replaced"]);
        for (const Json &time : one["aboutDay"].items())
            set.aboutDay.push_back(readWhen(time.toText(), basset::DateOrder::MonthFirst).when);
        project->dataSets.push_back(std::move(set));
    }
    return project;
}
