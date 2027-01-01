// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "recordid.h"

#include "text.h"

#include <algorithm>
#include <iterator>

namespace basset {

namespace {
std::map<std::string, const Record *> byId(const std::vector<IdRecord> &records)
{
    std::map<std::string, const Record *> found;
    for (const IdRecord &one : records)
        found.emplace(trimmed(one.id), &one.record);
    return found;
}

bool isUsable(const std::vector<IdRecord> &records)
{
    std::vector<std::string> ids;
    for (const IdRecord &one : records)
        ids.push_back(one.id);
    return checkIds(ids).result == IdCheck::Usable;
}
}

IdCheck checkIds(const std::vector<std::string> &ids)
{
    std::map<std::string, int> counts;
    for (const std::string &id : ids)
        ++counts[std::string(trimmed(id))];
    IdCheck check;
    // A column of blanks would otherwise look like one ID that is there many times.
    if (const auto blank = counts.find(""); blank != counts.end()) {
        check.result = IdCheck::Missing;
        check.rows = blank->second;
        return check;
    }
    for (const std::string &id : ids) {
        const std::string name(trimmed(id));
        if (counts[name] < 2)
            continue;
        if (check.result == IdCheck::Usable)
            check.example = name;
        check.result = IdCheck::Repeated;
        ++check.rows;
    }
    return check;
}

std::optional<IdComparison> compareById(const std::vector<IdRecord> &ours, const std::vector<IdRecord> &theirs)
{
    if (!isUsable(ours) || !isUsable(theirs))
        return std::nullopt;
    const auto old = byId(ours);
    const auto now = byId(theirs);
    IdComparison result;
    for (const IdRecord &one : theirs) {
        const std::string id(trimmed(one.id));
        const auto it = old.find(id);
        if (it == old.end())
            result.added.push_back({id, one.record});
        else if (it->second->when == one.record.when && trimmed(it->second->text) == trimmed(one.record.text))
            ++result.same;
        else
            result.changed.push_back({id, *it->second, one.record});
    }
    std::copy_if(ours.begin(), ours.end(), std::back_inserter(result.absent),
                 [&](const IdRecord &one) { return !now.count(std::string(trimmed(one.id))); });
    return result;
}

}
