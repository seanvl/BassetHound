#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.
"""Checks a picture of an iPhone with "New project" open: is its main button above the keyboard?

Takes a 24 or 32 bit BMP with the light theme. The page around the window is darkened, so the
keyboard starts below the last dark row. Without a keyboard there is nothing to check, and it
says so, because a simulator doesn't always show one.
"""

import struct
import sys


def read(path):
    data = open(path, "rb").read()
    start, = struct.unpack_from("<I", data, 10)
    width, height = struct.unpack_from("<ii", data, 18)
    size = struct.unpack_from("<H", data, 28)[0] // 8
    row = (width * size + 3) // 4 * 4

    def pixel(x, y):
        line = height - 1 - y if height > 0 else y
        blue, green, red = data[start + line * row + x * size:][:3]
        return red, green, blue

    return width, abs(height), pixel


def is_page(color):  # white or its text, darkened by the window over it
    return max(color) < 125


def is_button(color):  # the orange of a main button, also in the screen's own colors
    red, green, blue = color
    return red > 215 and 80 < green < 150 and blue < 90


def main(path):
    width, height, pixel = read(path)
    # Close to the edge: beside the window, and clear of its text.
    edge = [pixel(width // 100, y) for y in range(height)]
    page = [y for y in range(height) if is_page(edge[y])]
    button = [y for y in range(0, height, 2) if any(is_button(pixel(x, y)) for x in range(width // 2, width * 9 // 10, 8))]
    if not page or not button:
        print("::error::There is no window with a main button over a darkened page")
        return 1
    keyboard = page[-1] + 1
    shown = "%.0f%%" % (100 * button[-1] / height), "%.0f%%" % (100 * keyboard / height)
    if keyboard > height * 0.95:
        print("::notice::No keyboard in the picture. The main button ends at %s of the height" % shown[0])
        return 0
    print("::notice::The main button ends at %s of the height, and the keyboard starts at %s" % shown)
    if button[-1] >= keyboard:
        print("::error::The keyboard covers the main button")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
