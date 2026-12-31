#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Writes a folder of made-up projects, to try a long project list with.

    tools/make_projects.py /tmp/basset        a dozen, as in tests/projects
    tools/make_projects.py /tmp/basset 500    and more, up to 500

They are text. The tests have a tool that puts them in a folder for the app:

    build/linux/tests/make_data /tmp/basset /tmp/basset-data
    build/linux/src/app/bassethound --data /tmp/basset-data
"""

import json
import pathlib
import sys

FOLDERS = [("health", "Health", ""), ("sleep", "Sleep", "health"), ("home", "House", ""),
           ("money", "Money", ""), ("old", "Older years", "money")]
# name, folder, description, data, created, opened, favorite
PROJECTS = [
    ("My mood", "health", "Does more daylight help?", ["Mood", "Sleep", "Coffee"], "2026-03-02", "2026-12-29", True),
    ("Back pain", "health", "", ["Pain", "Steps", "Hours sitting"], "2026-05-11", "2026-10-02", False),
    ("New mattress", "sleep", "Before and after the change in June", ["Hours asleep", "Woke up"], "2026-04-20", "2026-12-20", False),
    ("Naps", "sleep", "", ["Minutes"], "2025-08-09", "2025-09-01", False),
    ("Heating", "home", "Gas used against how cold it was", ["Gas", "Indoor temperature"], "2025-11-01", "2026-12-28", True),
    ("Garden", "home", "", ["Rain", "Tomatoes picked"], "2026-04-01", "2026-09-14", False),
    ("Groceries", "money", "", ["Spent"], "2026-01-05", "2026-11-30", False),
    ("Gold and rates", "money", "Do they move together?", ["Gold", "Interest rate"], "2026-07-19", "2026-12-15", False),
    ("Groceries 2024", "old", "", ["Spent"], "2024-01-03", "2024-12-31", False),
    ("Groceries 2025", "old", "", ["Spent"], "2025-01-02", "2025-12-31", False),
    ("Running", "", "Training for a half marathon", ["Distance", "Pace", "Resting pulse"], "2026-08-01", "2026-12-30", False),
    ("Ideas", "", "", [], "2026-12-01", "", False),
]


def main():
    target = pathlib.Path(sys.argv[1])
    count = int(sys.argv[2]) if len(sys.argv) > 2 else len(PROJECTS)
    if target.exists() and any(target.iterdir()):
        sys.exit(f"{target} is not empty. Name a new folder.")
    (target / "projects").mkdir(parents=True)
    entries = []
    for i in range(count):
        name, folder, description, data, created, opened, favorite = PROJECTS[i % len(PROJECTS)]
        round_ = i // len(PROJECTS)
        if round_:
            name = f"{name} {round_ + 1}"
        key = f"made-up-{i + 1:03}"
        days = 365 if round_ else 2
        sets = [{"id": f"{key}-{n}", "name": measure, "unit": "", "kind": "number", "combine": "average",
                 "low": 0, "high": 10, "decimalComma": False, "source": "made-up.csv",
                 "records": [[f"2026-{d // 31 + 1:02}-{d % 28 + 1:02}", str((d * 7 + n) % 10)] for d in range(days)]}
                for n, measure in enumerate(data)]
        project = {"id": key, "name": name, "description": description, "main": "",
                   "created": f"{created}T12:00:00Z", "dataSets": sets, "layers": []}
        text = json.dumps(project, ensure_ascii=False, indent=None if round_ else 1)
        (target / "projects" / f"{key}.json").write_text(text + "\n", encoding="utf-8")
        entries.append({"id": key, "in": folder, "opened": opened and f"{opened}T12:00:00Z", "favorite": favorite})
    library = {"format": 1, "sort": "opened",
               "folders": [{"id": key, "name": name, "in": parent, "open": True} for key, name, parent in FOLDERS],
               "projects": entries}
    (target / "library.json").write_text(json.dumps(library, indent=1) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
