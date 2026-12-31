#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Writes the made-up files in samples/. Nobody's real data.

The mood in mood-and-sleep.csv is given a real link with hours of daylight in
Oslo and with sleep, so the app has something true to find.
"""

import csv
import math
import random
from datetime import date, timedelta
from pathlib import Path

OSLO = math.radians(59.9)
FOLDER = Path(__file__).resolve().parent.parent / "samples"


def daylight(day):
    tilt = 0.4093 * math.sin(2 * math.pi * (day.timetuple().tm_yday - 81) / 365)
    return 24 / math.pi * math.acos(-math.tan(OSLO) * math.tan(tilt))


def write(name, rows):
    with open(FOLDER / name, "w", newline="", encoding="utf-8") as file:
        csv.writer(file, lineterminator="\n").writerows(rows)


def main():
    rng = random.Random(11)
    days = [date(2025, 1, 1) + timedelta(days=i) for i in range(365)]

    rows = [["Date", "Mood", "Sleep", "Coffee", "Note"]]
    drift = 0.0
    for day in days:
        sleep = min(9.8, max(4.2, rng.gauss(7.3, 0.8)))
        drift = 0.6 * drift + rng.gauss(0, 0.5)
        score = 5.7 + 0.24 * (daylight(day) - 12.2) + 0.5 * (sleep - 7.3) + drift + rng.gauss(0, 0.8)
        mood = "" if rng.random() < 0.05 else min(10, max(1, round(score)))
        note = rng.choice(["Long walk", "Quiet day", "Dinner with friends, very late"]) \
            if rng.random() < 0.04 else ""
        rows.append([day.isoformat(), mood, f"{sleep:.1f}", rng.choice(["yes", "no"]), note])
    write("mood-and-sleep.csv", rows)

    # Three mistakes: no date, a day that does not exist and one value too many.
    broken = [list(row) for row in rows[:121]]
    broken[13][0] = ""
    broken[60][0] = "2025-02-30"
    broken[97].append("extra")
    write("mood-with-mistakes.csv", broken)

    # Columns the app has not seen before.
    rows = [["day", "noise", "win", "room"]]
    for i, day in enumerate(days):
        window = rng.random() < 0.45
        noise = min(68, max(31, round(rng.gauss(51 if window else 44, 5))))
        rows.append([f"{day:%b} {day.day}, {day.year}", noise, "y" if window else "n",
                     ["Front", "Back", "Attic"][i // 19 % 3]])
    write("house-log.csv", rows)

    # The same log a month later: December again, with one value corrected, and January.
    later = [rows[0]] + [list(row) for row in rows[-31:]]
    later[10][1] += 3
    for i in range(31):
        later.append([f"Jan {i + 1}, 2026", 40 + i * 7 % 19, "yn"[i % 3 == 0], "Front"])
    write("house-log-later.csv", later)

    # Two columns of dates, and only the user knows which one matters.
    rows = [["Reported", "Repaired", "Cost", "Room"]]
    pick = random.Random(12)  # its own, so that the other files stay as they are
    for i in range(60):
        reported = days[i * 6]
        repaired = reported + timedelta(days=pick.randint(1, 30))
        rows.append([reported.isoformat(), repaired.isoformat(), pick.randint(20, 400),
                     pick.choice(["Kitchen", "Bathroom", "Hall"])])
    write("two-dates.csv", rows)

    # Every date here can be read two ways, so the app has to ask.
    rows = [["Date", "Weight (kg)"]]
    for month in range(1, 13):
        rows.append([f"{month:02}/{(month * 5) % 12 + 1:02}/2025", f"{72 + rng.gauss(0, 0.7):.1f}"])
    write("unclear-dates.csv", rows)


if __name__ == "__main__":
    main()
