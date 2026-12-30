#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Checks that the app fills a phone's whole screen, with no bars at the edges.

Takes pictures saved as uncompressed BMP files. The left margin of the app is
empty, so from top to bottom it should be a single color.
"""

import struct
import sys


def margin_colors(path):
    with open(path, "rb") as file:
        data = file.read()
    start = struct.unpack_from("<I", data, 10)[0]
    width, height, _, bits = struct.unpack_from("<iiHH", data, 18)
    if data[:2] != b"BM" or bits not in (24, 32):
        sys.exit(f"{path} is not a picture this can read")
    size = bits // 8
    row = (width * size + 3) // 4 * 4
    column = width // 100
    lines = [data[start + y * row + column * size:][:3] for y in range(abs(height))]
    return lines if height < 0 else lines[::-1]


failed = False
for path in sys.argv[1:]:
    colors = margin_colors(path)
    middle = colors[len(colors) // 2]
    wrong = [y for y, color in enumerate(colors)
             if max(abs(a - b) for a, b in zip(color, middle)) > 8]
    print(f"{path}: {len(colors)} lines, {len(wrong)} of another color")
    if wrong:
        print(f"  from line {wrong[0]} to line {wrong[-1]}")
        failed = True
sys.exit(failed)
