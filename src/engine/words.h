// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "link.h"
#include "weather.h"

#include <string>

// The answer in plain words. It says what the records show, and never claims a
// cause or suggests a remedy.
namespace basset {

// What a layer is called and how more or less of it is said.
struct LayerWords
{
    std::string name; // "daylight"
    std::string more; // "Longer days"
    std::string less; // "Shorter days"
    std::string caution; // what else could explain a link, or nothing
};
LayerWords wordsFor(Layer layer);
// The same for a data set. `category` is the one that went with the most of the measure,
// when the data set is a category.
LayerWords wordsFor(const Reading &reading, const std::string &category = {});

struct AnswerWords
{
    std::string verdict; // "There is a link"
    std::string sentence; // "Longer days went with a better mood."
    std::string more; // what that does and does not mean
};

AnswerWords inWords(const Answer &answer, const Reading &measure, const LayerWords &layer);

}
