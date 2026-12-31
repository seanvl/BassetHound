# Basset Hound

Data simplification, correlation and visualization app.

Basset Hound will bring together records that have a date or time, tidy them up,
and show them on one chart so you can see what goes with what. It is free and
open source.

**Status:** early. You can create a project, import a CSV file, check how the app
reads it, and see it on a chart. You can also add the hours of daylight in your
city and read whether they go together. Projects can go in folders, and
the list can be searched, sorted and filtered. Projects stay on your device.

## Build it

On Linux, install Qt 6 and type `make run`. [BUILDING.md](BUILDING.md) has the
details for Linux, Mac, iPhone and iPad.

[ARCHITECTURE.md](ARCHITECTURE.md) explains how the code is organized, and
[CONTRIBUTING.md](CONTRIBUTING.md) how to help.

## License

Basset Hound is under the [Mozilla Public License 2.0](LICENSE). It uses the
free version of [Qt](https://www.qt.io/) under the
[LGPL version 3](https://doc.qt.io/qt-6/lgpl.html).

The list of cities comes from [GeoNames](https://www.geonames.org/) under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). `tools/make_cities.py`
shortens and reorders it.
