// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "json.h"

#include "text.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace basset {

static const Json Nothing;

void Json::set(std::string name, Json value)
{
    m_names.push_back(std::move(name));
    m_items.push_back(std::move(value));
}

const Json &Json::operator[](std::string_view name) const
{
    const auto it = std::find(m_names.begin(), m_names.end(), name);
    return it == m_names.end() ? Nothing : m_items[static_cast<std::size_t>(it - m_names.begin())];
}

const Json &Json::at(std::size_t index) const
{
    return index < m_items.size() ? m_items[index] : Nothing;
}

Json Json::except(const std::vector<std::string_view> &names) const
{
    Json others = object();
    for (std::size_t i = 0; i < m_names.size(); ++i) {
        if (std::find(names.begin(), names.end(), m_names[i]) == names.end())
            others.set(m_names[i], m_items[i]);
    }
    return others;
}

void Json::addMissing(const Json &other)
{
    for (std::size_t i = 0; i < other.m_names.size(); ++i) {
        if (std::find(m_names.begin(), m_names.end(), other.m_names[i]) == m_names.end())
            set(other.m_names[i], other.m_items[i]);
    }
}

static void writeText(std::string &out, std::string_view text)
{
    out += '"';
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char buffer[8];
            std::snprintf(buffer, sizeof buffer, "\\u%04x", static_cast<unsigned>(c));
            out += buffer;
        } else {
            out += c;
        }
    }
    out += '"';
}

void Json::writeTo(std::string &out) const
{
    switch (m_type) {
    case Null:
        out += "null";
        break;
    case Bool:
        out += m_bool ? "true" : "false";
        break;
    case Number:
        out += std::isfinite(m_number) ? plain(m_number, 17) : "null";
        break;
    case Text:
        writeText(out, m_text);
        break;
    case List:
    case Object:
        out += m_type == List ? '[' : '{';
        for (std::size_t i = 0; i < m_items.size(); ++i) {
            if (i)
                out += ',';
            if (m_type == Object) {
                writeText(out, m_names[i]);
                out += ':';
            }
            m_items[i].writeTo(out);
        }
        out += m_type == List ? ']' : '}';
        break;
    }
}

std::string Json::write() const
{
    std::string out;
    writeTo(out);
    return out;
}

class JsonReader
{
public:
    explicit JsonReader(std::string_view text) : m_rest(text), m_length(text.size()) {}

    std::optional<Json> document()
    {
        auto value = read(0);
        skipSpace();
        return m_rest.empty() ? value : std::nullopt;
    }
    int line() const { return m_line; }

private:
    static constexpr int Deepest = 50;

    void skipSpace()
    {
        const auto start = std::min(m_rest.find_first_not_of(" \t\r\n"), m_rest.size());
        m_line += static_cast<int>(std::count(m_rest.begin(), m_rest.begin() + static_cast<std::ptrdiff_t>(start), '\n'));
        m_rest.remove_prefix(start);
    }
    bool take(std::string_view word)
    {
        if (!startsWith(m_rest, word))
            return false;
        m_rest.remove_prefix(word.size());
        return true;
    }

    std::optional<Json> read(int depth)
    {
        skipSpace();
        const int line = m_line;
        const std::size_t start = m_length - m_rest.size();
        auto value = readValue(depth);
        if (value) {
            value->m_line = line;
            value->m_start = start;
            value->m_end = m_length - m_rest.size();
        }
        return value;
    }

    std::optional<Json> readValue(int depth)
    {
        if (depth > Deepest || m_rest.empty())
            return std::nullopt;
        if (take("null"))
            return Json();
        if (take("true"))
            return Json(true);
        if (take("false"))
            return Json(false);
        if (m_rest[0] == '"') {
            auto value = text();
            return value ? std::optional(Json(std::move(*value))) : std::nullopt;
        }
        if (take("["))
            return items(Json::list(), ']', depth);
        if (take("{"))
            return items(Json::object(), '}', depth);
        const auto length = std::min(m_rest.find_first_not_of("+-.0123456789eE"), m_rest.size());
        const auto number = readPlainNumber(m_rest.substr(0, length));
        m_rest.remove_prefix(length);
        return number ? std::optional(Json(*number)) : std::nullopt;
    }

    std::optional<Json> items(Json value, char end, int depth)
    {
        const std::string_view close(&end, 1);
        skipSpace();
        if (take(close))
            return value;
        do {
            std::optional<std::string> name;
            if (value.type() == Json::Object) {
                skipSpace();
                name = text();
                skipSpace();
                if (!name || !take(":"))
                    return std::nullopt;
            }
            auto item = read(depth + 1);
            if (!item)
                return std::nullopt;
            if (name)
                value.set(std::move(*name), std::move(*item));
            else
                value.add(std::move(*item));
            skipSpace();
        } while (take(","));
        return take(close) ? std::optional(std::move(value)) : std::nullopt;
    }

    std::optional<std::uint32_t> hex()
    {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            const auto digit = m_rest.empty() ? std::string_view::npos
                : std::string_view("0123456789abcdef").find(lower(m_rest.substr(0, 1)));
            if (digit == std::string_view::npos)
                return std::nullopt;
            value = value * 16 + static_cast<std::uint32_t>(digit);
            m_rest.remove_prefix(1);
        }
        return value;
    }

    std::optional<std::string> text()
    {
        if (!take("\""))
            return std::nullopt;
        std::string out;
        while (!m_rest.empty()) {
            const char c = m_rest.front();
            m_rest.remove_prefix(1);
            if (c == '"')
                return out;
            if (c == '\n')
                ++m_line;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (m_rest.empty())
                break;
            const char escaped = m_rest.front();
            m_rest.remove_prefix(1);
            constexpr std::string_view codes = "\"\\/bfnrt";
            constexpr std::string_view meanings = "\"\\/\b\f\n\r\t";
            if (const auto i = codes.find(escaped); i != codes.npos) {
                out += meanings[i];
            } else if (escaped == 'u') {
                auto letter = hex();
                if (letter && *letter >= 0xd800 && *letter < 0xdc00 && take("\\u")) {
                    const auto second = hex();
                    if (!second || *second < 0xdc00 || *second >= 0xe000)
                        return std::nullopt;
                    letter = 0x10000 + ((*letter - 0xd800) << 10) + (*second - 0xdc00);
                }
                if (!letter)
                    return std::nullopt;
                appendLetter(out, *letter);
            } else {
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view m_rest;
    std::size_t m_length;
    int m_line = 1;
};

std::optional<Json> Json::read(std::string_view text, int *line)
{
    JsonReader reader(text);
    auto value = reader.document();
    if (line)
        *line = reader.line();
    return value;
}

}
