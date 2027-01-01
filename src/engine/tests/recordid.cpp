// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// IDs that records have in their source. All records are made up.

#include "check.h"
#include "recordid.h"

using namespace basset;

static IdRecord one(const std::string &id, int day, const std::string &text)
{
    return {id, {{*Day::from(2026, 3, day), When::WholeDay}, text}};
}

static void usable()
{
    CHECK(checkIds({"1", "01", "a", "A"}).result == IdCheck::Usable); // four names
    const IdCheck repeated = checkIds({"27", "28", " 27", "29", "28", "27"});
    CHECK(repeated.result == IdCheck::Repeated);
    SAME(repeated.example, "27");
    SAME(repeated.rows, 5);
    const IdCheck missing = checkIds({"1", "", " ", "2"});
    CHECK(missing.result == IdCheck::Missing);
    SAME(missing.rows, 2);
}

static void compared()
{
    const std::vector<IdRecord> ours{one("1", 2, "High"), one("2", 2, "High"), one("3", 3, "Low"), one("4", 4, "Low")};
    const auto result =
        compareById(ours, {one("3", 3, "Low "), one("2", 2, "Low"), one("5", 2, "High"), one("4", 5, "Low")});
    CHECK(result.has_value());
    SAME(result->same, 1);
    SAME(result->added.size(), size_t(1)); // it looks just like the first one, but it is another
    SAME(result->added[0].id, "5");
    SAME(result->changed.size(), size_t(2));
    SAME(result->changed[0].ours.text, "High");
    SAME(result->changed[0].theirs.text, "Low");
    CHECK(result->changed[1].theirs.when.day == *Day::from(2026, 3, 5)); // it moved to another day
    SAME(result->absent.size(), size_t(1));
    SAME(result->absent[0].id, "1");

    CHECK(!compareById(ours, {one("1", 2, "High"), one("1", 3, "High")}));
    CHECK(!compareById({one("", 2, "High")}, ours));
    SAME(compareById({}, ours)->added.size(), size_t(4));
}

int main()
{
    usable();
    compared();
    return report();
}
