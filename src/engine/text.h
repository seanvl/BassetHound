// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

// Small helpers for text, which is always UTF-8 here.
namespace basset {

std::string_view trimmed(std::string_view text);
// Trims, and turns every run of spaces or line breaks into one space.
std::string simplified(std::string_view text);
// Changes A to Z only. Other letters stay as they are.
std::string lower(std::string_view text);
bool startsWith(std::string_view text, std::string_view start);
bool containsAny(std::string_view text, std::initializer_list<std::string_view> words);
// The start of a long text, never cut in the middle of a letter.
std::string shortened(std::string_view text, std::size_t most);
// A number as a person would write it: 7.5, not 7.500000. Always with a point,
// whatever the computer's own settings are.
std::string plain(double number, int digits = 10);
// Digits with an optional sign, decimal point and exponent, and nothing else.
std::optional<double> readPlainNumber(std::string_view text);
// Adds one letter, given by its Unicode number.
void appendLetter(std::string &out, std::uint32_t letter);

// Turns the bytes of a file into UTF-8. Understands UTF-8, UTF-16 with its usual
// mark at the start and, for older files, Latin-1.
std::string decoded(std::string_view bytes);

}
