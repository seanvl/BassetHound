#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Writes data/cities.txt, the list that a user picks their city from.

The cities come from GeoNames (https://www.geonames.org, CC BY 4.0), through the
geonamescache package: pip install geonamescache==3.0.2
"""

from pathlib import Path

import geonamescache

FILE = Path(__file__).resolve().parent.parent / "data" / "cities.txt"


def main():
    names = geonamescache.GeonamesCache(min_city_population=15000)
    countries = names.get_countries()
    states = names.get_us_states()
    lines = []
    seen = set()
    for city in sorted(names.get_cities().values(), key=lambda c: (-c["population"], c["geonameid"])):
        code = city["countrycode"]
        country = countries[code]["name"] if code in countries else code
        region = states.get(city["admin1code"], {}).get("name", "") if code == "US" else ""
        # Two decimals is about a kilometer, which is plenty for daylight.
        line = (city["name"], region, country, f"{city['latitude']:.2f}", f"{city['longitude']:.2f}")
        # Parts of one city sometimes have the same name as the city.
        near = (*line[:3], round(city["latitude"]), round(city["longitude"]))
        if near not in seen:
            seen.add(near)
            lines.append("\t".join(line))
    header = "# Cities from GeoNames (https://www.geonames.org), CC BY 4.0. Largest first."
    FILE.write_text("\n".join([header, *lines]) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
