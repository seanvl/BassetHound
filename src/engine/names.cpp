// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "names.h"

#include "text.h"

#include <map>

namespace basset {

std::vector<std::string> sharedStarts(const std::vector<std::string> &names)
{
    // Every start of a name that ends with a whole word, but not the name itself.
    const auto startsOf = [](const std::string &name) {
        std::vector<std::string> starts;
        for (std::size_t i = 1; i + 1 < name.size(); ++i) {
            if (name[i] == ' ' || name[i] == '_' || name[i] == '-' || name[i] == '.')
                starts.push_back(name.substr(0, i));
        }
        return starts;
    };
    std::map<std::string, std::size_t> counts;
    for (const std::string &name : names) {
        for (const std::string &start : startsOf(simplified(name)))
            ++counts[lower(start)];
    }
    std::map<std::string, std::string> spelled; // the first way, as some differ in capitals
    std::vector<std::string> shared;
    for (const std::string &name : names) {
        std::string best;
        std::size_t most = 1;
        for (const std::string &start : startsOf(simplified(name))) {
            const std::size_t count = counts[lower(start)];
            if (count < names.size() && count > 1 && count >= most) { // the longest of those
                best = start;
                most = count;
            }
        }
        shared.push_back(best.empty() ? best : spelled.emplace(lower(best), best).first->second);
    }
    return shared;
}

}
