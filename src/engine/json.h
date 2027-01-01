// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Just enough JSON to read and write the app's own files.
namespace basset {

class Json
{
public:
    enum Type { Null, Bool, Number, Text, List, Object };

    Json() = default;
    Json(bool value) : m_type(Bool), m_bool(value) {}
    Json(double value) : m_type(Number), m_number(value) {}
    Json(int value) : m_type(Number), m_number(value) {}
    Json(std::string value) : m_type(Text), m_text(std::move(value)) {}
    Json(const char *value) : m_type(Text), m_text(value) {}
    static Json list() { return Json(List); }
    static Json object() { return Json(Object); }

    Type type() const { return m_type; }
    // Each of these gives the fallback when the value is something else.
    bool toBool(bool fallback = false) const { return m_type == Bool ? m_bool : fallback; }
    double toNumber(double fallback = 0) const { return m_type == Number ? m_number : fallback; }
    const std::string &toText() const { return m_text; }
    const std::vector<Json> &items() const { return m_items; }
    const std::vector<std::string> &names() const { return m_names; }

    void add(Json item) { m_items.push_back(std::move(item)); }
    void set(std::string name, Json value);
    // Null if there is nothing by that name, or in that place.
    const Json &operator[](std::string_view name) const;
    const Json &at(std::size_t index) const;
    // What an object holds under other names than these.
    Json except(const std::vector<std::string_view> &names) const;
    // Adds what another object holds, but only under names that this one lacks.
    void addMissing(const Json &other);

    std::string write() const;
    // Nothing if the text is not complete, correct JSON. Then `line` is where that shows.
    static std::optional<Json> read(std::string_view text, int *line = nullptr);
    // Where it was in the text that was read, for telling a person. 0 if it was made here.
    int line() const { return m_line; }
    // The same as places in that text, from the first letter to the one after the last.
    std::size_t start() const { return m_start; }
    std::size_t end() const { return m_end; }

private:
    explicit Json(Type type) : m_type(type) {}
    void writeTo(std::string &out) const;
    friend class JsonReader;

    Type m_type = Null;
    int m_line = 0;
    std::size_t m_start = 0;
    std::size_t m_end = 0;
    bool m_bool = false;
    double m_number = 0;
    std::string m_text;
    std::vector<Json> m_items; // of a list or an object
    std::vector<std::string> m_names; // of an object, in the same order
};

}
