// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "text.h"

#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace basset {
namespace {
bool isSpace(char c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isUtf8(std::string_view bytes)
{
    for (std::size_t i = 0; i < bytes.size();) {
        const auto first = static_cast<unsigned char>(bytes[i]);
        const int more = first < 0x80 ? 0 : first >= 0xc2 && first < 0xe0 ? 1
            : (first & 0xf0) == 0xe0 ? 2 : first >= 0xf0 && first < 0xf5 ? 3 : -1;
        if (more < 0 || i + static_cast<std::size_t>(more) >= bytes.size())
            return false;
        std::uint32_t letter = first & (more == 0 ? 0x7f : 0x3f >> more);
        for (int j = 1; j <= more; ++j) {
            const auto next = static_cast<unsigned char>(bytes[i + static_cast<std::size_t>(j)]);
            if ((next & 0xc0) != 0x80)
                return false;
            letter = (letter << 6) | (next & 0x3f);
        }
        if ((more == 2 && (letter < 0x800 || (letter >= 0xd800 && letter < 0xe000)))
            || (more == 3 && (letter < 0x10000 || letter > 0x10ffff)))
            return false;
        i += static_cast<std::size_t>(more) + 1;
    }
    return true;
}

std::string fromUtf16(std::string_view bytes, bool littleEnd)
{
    std::string out;
    const auto unit = [&](std::size_t i) {
        const auto a = static_cast<unsigned char>(bytes[i]);
        const auto b = static_cast<unsigned char>(bytes[i + 1]);
        return static_cast<std::uint32_t>(littleEnd ? b << 8 | a : a << 8 | b);
    };
    for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
        std::uint32_t letter = unit(i);
        if (letter >= 0xd800 && letter < 0xdc00 && i + 3 < bytes.size()) {
            const std::uint32_t second = unit(i + 2);
            if (second >= 0xdc00 && second < 0xe000) {
                letter = 0x10000 + ((letter - 0xd800) << 10) + (second - 0xdc00);
                i += 2;
            }
        }
        appendLetter(out, letter >= 0xd800 && letter < 0xe000 ? 0xfffd : letter);
    }
    return out;
}
}

void appendLetter(std::string &out, std::uint32_t letter)
{
    const auto add = [&out](std::uint32_t byte) { out += static_cast<char>(byte); };
    if (letter < 0x80) {
        add(letter);
    } else if (letter < 0x800) {
        add(0xc0 | (letter >> 6));
        add(0x80 | (letter & 0x3f));
    } else if (letter < 0x10000) {
        add(0xe0 | (letter >> 12));
        add(0x80 | ((letter >> 6) & 0x3f));
        add(0x80 | (letter & 0x3f));
    } else {
        add(0xf0 | (letter >> 18));
        add(0x80 | ((letter >> 12) & 0x3f));
        add(0x80 | ((letter >> 6) & 0x3f));
        add(0x80 | (letter & 0x3f));
    }
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && isSpace(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && isSpace(text.back()))
        text.remove_suffix(1);
    return text;
}

std::string simplified(std::string_view text)
{
    std::string out;
    for (const char c : trimmed(text)) {
        if (!isSpace(c))
            out += c;
        else if (out.back() != ' ')
            out += ' ';
    }
    return out;
}

std::string lower(std::string_view text)
{
    std::string out(text);
    for (char &c : out) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

bool startsWith(std::string_view text, std::string_view start)
{
    return text.substr(0, start.size()) == start;
}

bool containsAny(std::string_view text, std::initializer_list<std::string_view> words)
{
    return std::any_of(words.begin(), words.end(), [&](std::string_view word) {
        return text.find(word) != std::string_view::npos;
    });
}

std::string shortened(std::string_view text, std::size_t most)
{
    if (text.size() <= most)
        return std::string(text);
    while (most > 0 && (static_cast<unsigned char>(text[most]) & 0xc0) == 0x80)
        --most;
    return std::string(text.substr(0, most)) + "\u2026";
}

std::string plain(double number, int digits)
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream.precision(digits);
    stream << number;
    return stream.str();
}

std::optional<double> readPlainNumber(std::string_view text)
{
    const auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
    std::size_t i = 0;
    const auto digits = [&] {
        const std::size_t start = i;
        while (i < text.size() && isDigit(text[i]))
            ++i;
        return i > start;
    };
    const auto sign = [&] { i += i < text.size() && (text[i] == '-' || text[i] == '+'); };
    sign();
    bool any = digits();
    if (i < text.size() && text[i] == '.') {
        ++i;
        any = digits() || any;
    }
    if (any && i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        sign();
        any = digits();
    }
    if (!any || i != text.size())
        return std::nullopt;
    // A stream with the plain locale reads a point as a point on every computer.
    std::istringstream stream{std::string(text)};
    stream.imbue(std::locale::classic());
    double value = 0;
    stream >> value;
    return !stream.fail() && std::isfinite(value) ? std::optional(value) : std::nullopt;
}

std::string decoded(std::string_view bytes)
{
    if (startsWith(bytes, "\xff\xfe"))
        return fromUtf16(bytes.substr(2), true);
    if (startsWith(bytes, "\xfe\xff"))
        return fromUtf16(bytes.substr(2), false);
    if (startsWith(bytes, "\xef\xbb\xbf"))
        bytes.remove_prefix(3);
    if (isUtf8(bytes))
        return std::string(bytes);
    std::string out;
    for (const char c : bytes)
        appendLetter(out, static_cast<unsigned char>(c));
    return out;
}

}
