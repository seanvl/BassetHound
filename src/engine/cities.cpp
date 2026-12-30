// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "cities.h"

#include "text.h"

#include <algorithm>
#include <array>
#include <unordered_map>

namespace basset {
namespace {
struct Letters { std::string_view plain, written; };

// The letters that appear in the list of cities, and what to type for them.
constexpr std::array<Letters, 25> Folds{{
    {"'", "ʻ‘’"},
    {"-", "–"},
    {"a", "ÀÁÂÃÄÅàáâãäåĀāĂăĄąƏǍǎǞǟǠǡǺǻȀȁȂȃȦȧəạảẤấầẩậắằ"},
    {"ae", "Ææ"},
    {"c", "ÇçĆćĈĉĊċČč"},
    {"d", "ÐðĎďĐđḍḏḐḑ"},
    {"e", "ÈÉÊËèéêëĒēĔĕĖėĘęĚěȄȅȆȇȨȩẽếềễệ"},
    {"g", "ĜĝĞğĠġĢģǦǧǴǵ"},
    {"h", "ĤĥĦħȞȟḤḥḨḩẖ"},
    {"i", "ÌÍÎÏìíîïĨĩĪīĬĭĮįİıǏǐȈȉȊȋḯỉị"},
    {"j", "Ĵĵǰ"},
    {"k", "ĶķǨǩ"},
    {"l", "ĹĺĻļĽľŁł"},
    {"n", "ÑñŃńŅņŇňŊŋǸǹṅ"},
    {"o", "ÒÓÔÕÖØòóôõöøŌōŎŏŐőƠơǑǒǪǫǬǭȌȍȎȏȪȫȬȭȮȯȰȱọỏốồổỗộớờợ"},
    {"oe", "Œœ"},
    {"r", "ŔŕŖŗŘřȐȑȒȓṞ"},
    {"s", "ŚśŜŝŞşŠšȘșṢṣ"},
    {"ss", "ß"},
    {"t", "ŢţŤťȚțṬṭ"},
    {"th", "Þþ"},
    {"u", "ÙÚÛÜùúûüŨũŪūŬŭŮůŰűŲųƯưǓǔǕǖǗǘǙǚǛǜȔȕȖȗụủứừửự"},
    {"w", "Ŵŵ"},
    {"y", "ÝýÿŶŷŸȲȳỳỷỹ"},
    {"z", "ŹźŻżŽžẔẕ"},
}};

std::size_t letterSize(char first)
{
    const auto byte = static_cast<unsigned char>(first);
    return byte < 0x80 ? 1 : byte < 0xe0 ? 2 : byte < 0xf0 ? 3 : 4;
}

const std::unordered_map<std::string_view, std::string_view> &foldTable()
{
    static const auto table = [] {
        std::unordered_map<std::string_view, std::string_view> made;
        for (const auto &[plain, written] : Folds) {
            for (std::size_t i = 0; i < written.size(); i += letterSize(written[i]))
                made[written.substr(i, letterSize(written[i]))] = plain;
        }
        return made;
    }();
    return table;
}
}

std::string folded(std::string_view text)
{
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        const std::string_view letter = text.substr(i, letterSize(text[i]));
        i += letter.size();
        const auto fold = letter.size() > 1 ? foldTable().find(letter) : foldTable().end();
        if (fold != foldTable().end())
            out += fold->second;
        else if (letter.size() != 2 || letter[0] != '\xcc') // an accent on its own
            out += letter;
    }
    return lower(out);
}

// "portland or" should find "Portland, Oregon", so commas don't count.
static std::string searchable(std::string_view text)
{
    std::string out = folded(simplified(text));
    out.erase(std::remove(out.begin(), out.end(), ','), out.end());
    return out;
}

Cities::Cities(std::string_view text)
{
    while (!text.empty()) {
        std::string_view line = text.substr(0, text.find('\n'));
        text.remove_prefix(line.size() < text.size() ? line.size() + 1 : text.size());
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line[0] == '#')
            continue;
        std::array<std::string_view, 5> parts;
        for (auto &part : parts) {
            part = line.substr(0, line.find('\t'));
            line.remove_prefix(part.size() < line.size() ? part.size() + 1 : line.size());
        }
        const auto latitude = readPlainNumber(parts[3]);
        const auto longitude = readPlainNumber(parts[4]);
        if (!latitude || !longitude)
            continue;
        std::string name(parts[0]);
        for (const std::string_view part : {parts[1], parts[2]}) {
            if (!part.empty())
                name.append(", ").append(part);
        }
        m_folded.push_back(searchable(name));
        m_cities.push_back({std::move(name), {*latitude, *longitude}});
    }
}

std::vector<City> Cities::find(std::string_view typed, std::size_t most) const
{
    const std::string wanted = searchable(typed);
    std::vector<City> starts;
    std::vector<City> others;
    if (wanted.empty())
        return starts;
    for (std::size_t i = 0; i < m_cities.size() && starts.size() < most; ++i) {
        const std::string &name = m_folded[i];
        const auto at = name.find(wanted);
        if (at == 0)
            starts.push_back(m_cities[i]);
        else if (at != name.npos && name[at - 1] == ' ' && others.size() < most)
            others.push_back(m_cities[i]);
    }
    for (std::size_t i = 0; i < others.size() && starts.size() < most; ++i)
        starts.push_back(others[i]);
    return starts;
}

}
