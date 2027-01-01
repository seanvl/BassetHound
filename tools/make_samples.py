#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Writes the made-up files in samples/, and made-up weather for the tests.
Nobody's real data.

The mood in mood-and-sleep.csv is given a real link with hours of daylight in
Oslo and with sleep, so the app has something true to find.
"""

import csv
import json
import math
import random
from datetime import date, timedelta
from pathlib import Path

OSLO = math.radians(59.9)
ROOT = Path(__file__).resolve().parent.parent
FOLDER = ROOT / "samples"


def daylight(day):
    tilt = 0.4093 * math.sin(2 * math.pi * (day.timetuple().tm_yday - 81) / 365)
    return 24 / math.pi * math.acos(-math.tan(OSLO) * math.tan(tilt))


def write(name, rows):
    with open(FOLDER / name, "w", newline="", encoding="utf-8") as file:
        csv.writer(file, lineterminator="\n").writerows(rows)


def write_weather(days):
    """Made-up weather in the shape of an answer from NASA POWER."""
    rng = random.Random(5)
    names = ("T2M", "PRECTOTCORR", "SNODP", "CLOUD_AMT", "PS")
    figures = {name: {} for name in names}
    snow = 20.0
    drift = 0.0
    for day in days:
        drift = 0.7 * drift + rng.gauss(0, 2)
        warmth = 6 + 1.4 * (daylight(day) - 12.2) + drift
        rain = round(rng.expovariate(1 / 6), 2) if rng.random() < 0.35 else 0.0
        snow = min(60.0, snow + rain) if warmth < 0 else max(0.0, snow - warmth)
        cloud = min(100, max(0, rng.gauss(80 if rain else 50, 18)))
        values = (warmth, rain, snow, cloud, 98.5 + rng.gauss(0, 0.9))
        for name, value in zip(names, values):
            figures[name][f"{day:%Y%m%d}"] = round(value, 2)
    figures["T2M"]["20250310"] = -999.0  # how NASA writes a missing figure
    answer = {"properties": {"parameter": figures},
              "header": {"title": "Made up", "api": {"version": "v0"}, "fill_value": -999.0}}
    with open(ROOT / "tests" / "made-up-weather.json", "w", encoding="utf-8", newline="\n") as file:
        file.write(json.dumps(answer) + "\n")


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

    # Many columns at once, as a home full of sensors would give.
    kinds = [("temperature (\u00b0C)", 21, 3, 0.4), ("humidity (%)", 48, 6, 2), ("CO2 (ppm)", 720, -60, 40),
             ("noise (dB)", 44, 0, 3), ("light (lux)", 260, 120, 25)]
    homes = random.Random(13)
    sensors = [(room, *kind) for room in ("Kitchen", "Living room", "Bedroom", "Office", "Bathroom", "Hall",
                                          "Attic", "Basement") for kind in kinds]
    rows = [["Day"] + [f"{room} {name}" for room, name, *_ in sensors]]
    drifts = [0.0] * len(sensors)
    for day in days:
        row = [day.isoformat()]
        for i, (_, _, middle, summer, spread) in enumerate(sensors):
            drifts[i] = 0.85 * drifts[i] + homes.gauss(0, spread)
            value = middle + summer * (daylight(day) - 12.2) / 6 + drifts[i]
            row.append(f"{value:.1f}" if middle < 100 else round(value))
        rows.append(row)
    write("home-sensors.csv", rows)

    # Every date here can be read two ways, so the app has to ask.
    rows = [["Date", "Weight (kg)"]]
    for month in range(1, 13):
        rows.append([f"{month:02}/{(month * 5) % 12 + 1:02}/2025", f"{72 + rng.gauss(0, 0.7):.1f}"])
    write("unclear-dates.csv", rows)

    # A weekly medication at three strengths and a daily one. Mood goes up with the dose of the
    # first, and drops for some days when it is skipped. Days of the second without a record
    # stay empty.
    doses = random.Random(14)
    skips = {105, 154, 196, 245, 301}
    rows = [["Date", "Mood", "Medication A", "Medication B"]]
    for i, day in enumerate(days):
        strength = 0 if i < 70 else 10 if i < 140 else 20 if i < 231 else 30
        weekly = "" if not strength or i % 7 else "skipped" if i in skips else f"{strength} mg"
        chance = doses.random()
        daily = "" if i < 30 or chance < 0.03 else "skipped" if chance < 0.09 else "taken"
        low = 1.8 if any(0 <= i - skip <= 3 for skip in skips) else 0
        mood = 4.4 + 0.07 * strength - low + doses.gauss(0, 1)
        rows.append([day.isoformat(), min(10, max(1, round(mood))), weekly, daily])
    write("medication.csv", rows)

    # Two doses a day with their times, and some moods a day. Mood is better for some hours after
    # the larger amount in the morning, and the later dose makes no difference.
    hours = random.Random(16)
    rows = [["Date", "Mood", "Medication C"]]
    for i, day in enumerate(days[:90]):
        first = hours.choice([10, 20])
        second = hours.choice([5, 10])
        wake = 7 * 60 + hours.randint(0, 50)
        late = 17 * 60 + hours.randint(0, 50)
        at = [(wake, "", f"{first} mg"), (late, "", "skipped" if i % 30 == 20 else f"{second} mg")]
        for minutes, middle in ((wake + hours.randint(60, 200), 4 + first / 10), (late + hours.randint(40, 150), 5)):
            if hours.random() < 0.9:
                at.append((minutes, min(10, max(1, round(middle + hours.gauss(0, 1)))), ""))
        rows += [[f"{day.isoformat()} {minutes // 60:02}:{minutes % 60:02}", mood, dose] for minutes, mood, dose in sorted(at, key=lambda one: one[0])]
        if i % 15 == 0:
            rows.append([day.isoformat(), 6, ""])  # about the whole day
    write("mood-after-dose.csv", rows)

    # Two amounts on March 7, and the same amount twice on March 21.
    spent = random.Random(15)
    rows = [["Date", "Mood", "Amount", "Steps"]]
    for i, day in enumerate(days[59:104]):
        amounts = [""] if spent.random() < 0.4 else [spent.choice(["5.00", "8.20", "12.50", "23.10"])]
        amounts = ["5.00", "12.50"] if i == 6 else ["5.00", "5.00"] if i == 20 else amounts
        rows.append([day.isoformat(), spent.randint(3, 9), amounts[0], spent.randint(3000, 12000)])
        rows += [[day.isoformat(), "", more, ""] for more in amounts[1:]]
    write("spending.csv", rows)

    write_weather(days)


if __name__ == "__main__":
    main()
