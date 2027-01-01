// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "pieces.h"

#include <algorithm>
#include <map>
#include <tuple>

namespace basset {
namespace {
constexpr std::int64_t Minute = 60 * 1000;
constexpr std::int64_t FullDay = 24 * 60 * Minute;
// A night that the source worked out anew can start at another time, and the night before or
// after it is further away than this.
constexpr std::int64_t SameNight = FullDay / 2;
}

Day Piece::day() const
{
    const std::int64_t local = start + zone * Minute;
    return Day(static_cast<int>((local >= 0 ? local : local - FullDay + 1) / FullDay));
}

PieceChanges comparePieces(const std::vector<Piece> &before, const std::vector<Piece> &now)
{
    using Key = std::tuple<std::int64_t, std::int64_t, std::string>;
    const auto key = [](const Piece &piece) { return Key(piece.start, piece.end, piece.value); };
    // Two devices can have recorded the very same.
    std::map<Key, int> unmatched;
    std::vector<std::int64_t> starts;
    for (const Piece &piece : now) {
        ++unmatched[key(piece)];
        starts.push_back(piece.start);
    }
    std::sort(starts.begin(), starts.end());

    PieceChanges changes;
    for (const Piece &piece : before) {
        const auto same = unmatched.find(key(piece));
        if (same != unmatched.end() && same->second > 0) {
            --same->second;
            continue;
        }
        const auto near = std::lower_bound(starts.begin(), starts.end(), piece.start - SameNight);
        if (near != starts.end() && *near <= piece.start + SameNight)
            changes.gone.push_back(piece.id);
    }
    for (const Piece &piece : now) {
        int &left = unmatched[key(piece)];
        if (left > 0) {
            --left;
            changes.added.push_back(piece);
        }
    }
    return changes;
}

}
