// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "words.h"

namespace basset {

LayerWords wordsFor(Layer layer)
{
    constexpr auto seasons = "Weather follows the seasons, so something else that changes with them could be behind it.";
    switch (layer) {
    case Layer::Daylight:
        break;
    case Layer::Temperature:
        return {"temperature", "Warmer days", "Colder days", seasons};
    case Layer::Rain:
        return {"rain", "Wetter days", "Drier days", seasons};
    case Layer::Snow:
        return {"snow", "Days with more snow", "Days with less snow", seasons};
    case Layer::Cloud:
        return {"cloud cover", "Cloudier days", "Clearer days", seasons};
    case Layer::Pressure:
        return {"air pressure", "Days with higher air pressure", "Days with lower air pressure", seasons};
    }
    return {"daylight", "Longer days", "Shorter days",
            "Daylight follows the seasons, so something else that changes with them could be behind it."};
}

LayerWords wordsFor(const Reading &reading, const std::string &category)
{
    const std::string &name = reading.name;
    switch (reading.kind) {
    case Kind::Mood:
        return {name, "Days with a better mood", "Days with a worse mood", {}};
    case Kind::YesNo:
        if (!reading.yes.yes.empty()) {
            const std::string no = reading.yes.no.empty() ? "not \u201c" + reading.yes.yes + "\u201d" : reading.yes.no;
            return {name, "Days with " + name + " as " + reading.yes.yes, "Days with " + name + " as " + no, {}};
        }
        if (reading.isAboutMood())
            return {name, "Days with a good mood", "Days without a good mood", {}};
        return {name, "Days when " + name + " was yes", "Days when " + name + " was no", {}};
    case Kind::Category:
        return {name, "Days when " + name + " was " + category, {}, {}};
    case Kind::Medication:
        return {name, "Days with " + name, "Days without " + name, {}};
    default:
        return {name, "Days with higher " + name, "Days with lower " + name, {}};
    }
}

AnswerWords inWords(const Answer &answer, const Reading &measure, const LayerWords &layer)
{
    const bool isMood = measure.isAboutMood();
    const std::string measured = isMood ? "your mood" : measure.name;

    if (answer.moreNeeded > 0) {
        const std::string days = std::to_string(answer.days) + (answer.days == 1 ? " day" : " days");
        return {"Not enough data", "Not enough days to say yet.",
                "These dates have " + days + " to compare. About " + std::to_string(answer.moreNeeded)
                    + " more are needed. Try a longer time range, or keep recording."};
    }
    if (!answer.correlation)
        return {"Not enough data", "Nothing changed, so there is nothing to compare.",
                "Either " + measured + " or " + layer.name + " was the same on every one of these days."};
    if (answer.verdict == Verdict::NoClearLink)
        return {"No clear link", "No clear link between " + layer.name + " and " + measured + ".",
                "That is worth knowing too: in these dates, one did not move with the other."};

    const bool isMoreOf = *answer.correlation > 0;
    const std::string better = measure.kind == Kind::YesNo
        ? (measure.yes.yes.empty() ? isMood ? "more days with a good mood" : "more days with " + measure.name
                                   : "more \u201c" + measure.yes.yes + "\u201d days")
        : isMood ? "a better mood" : "higher " + measure.name;
    std::string more = "They moved together in your records. That does not prove that one caused the other.";
    if (!layer.caution.empty())
        more += ' ' + layer.caution;
    const std::string sentence = (isMoreOf ? layer.more : layer.less) + " went with " + better;
    if (answer.verdict == Verdict::MayBeChance)
        return {"Could be chance", sentence + ", but that could be chance.",
                "At least one of them changed slowly here, and two things that have nothing to do with each other "
                "often seem to move together then. A longer time range can make it clearer."};
    return {answer.verdict == Verdict::StrongLink ? "There is a strong link" : "There is a link", sentence + '.', more};
}

}
