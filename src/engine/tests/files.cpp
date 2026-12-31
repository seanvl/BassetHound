// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Splitting CSV and JSON files up, and the text in them.

#include "helpers.h"
#include "csv.h"
#include "json.h"
#include "text.h"

using namespace basset;
using namespace std::string_literals;

static void csv()
{
    const auto table = readCsv("Date,Note\r\n2026-01-01,\"a, \"\"b\"\"\nsecond line\"\r\n\r\n2026-01-02, c \n,\n");
    SAME(table.names.size(), 2u);
    SAME(table.rows.size(), 2u); // blank lines and rows without anything are left out
    SAME(table.rows[0].cells[1], "a, \"b\"\nsecond line");
    SAME(table.rows[0].line, 2);
    SAME(table.rows[1].line, 5);
    SAME(table.rows[1].cells[1], "c");
    for (const auto text : {"a,b\n1,2", "a;b\n1;2", "a\tb\n1\t2", "a|b\n1|2", "\"a,,,\";b\n1;2"}) {
        const auto split = readCsv(text);
        SAME(split.names.size(), 2u);
        SAME(split.rows[0].cells[1], "2");
    }
}

static void text()
{
    SAME(decoded("caf\u00e9"), "caf\u00e9");
    SAME(decoded("\xef\xbb\xbf" "caf\u00e9"), "caf\u00e9");
    SAME(decoded("caf\xe9"), "caf\u00e9"); // Latin-1
    SAME(decoded("\xff\xfe" "a\0\xe9\0"s), "a\u00e9");
    SAME(decoded("\xfe\xff\0a\xd8\x3d\xde\x00"s), "a\U0001F600");
    SAME(shortened("caf\u00e9", 4), "caf\u2026"); // never half a letter
    SAME(simplified("  a \n b "), "a b");
}

static void json()
{
    const auto read = Json::read(R"( {"a": [1, -2.5e1, true, null], "b\n": "\u00e9\ud83d\ude00\"" , "c": {}} )");
    CHECK(read.has_value());
    SAME((*read)["a"].at(1).toNumber(), -25.0);
    SAME((*read)["b\n"].toText(), "\u00e9\U0001F600\"");
    SAME(Json::read(read->write())->write(), read->write());
    SAME(Json(0.1).write(), "0.10000000000000001");
    for (const auto text : {"", "{", "[1,]", "{\"a\"}", "\"open", "1 2", "nul", "\"\\x\"", "{1:2}"})
        CHECK(!Json::read(text));
    CHECK(!Json::read(std::string(100000, '['))); // never runs out of stack
}

int main()
{
    csv();
    text();
    json();
    return report();
}
