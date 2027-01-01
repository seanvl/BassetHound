# Basset Hound

Data simplification, correlation and visualization app.

Basset Hound will bring together records that have a date or time, tidy them up,
and show them on one chart so you can see what goes with what. It is free and
open source.

**Status:** early. You can create a project, import a CSV file, or on an iPhone or iPad
your mood, sleep and steps from Apple Health, check how the app reads it, and see it on
a chart. You can also log things by hand, with a yes or no unless you want more detail,
and see everything as yes or no. You can add the daylight and weather in
your city and read whether they go together. Projects can go in
folders, and the list can be searched, sorted and filtered.

## Privacy

Basset Hound keeps your data on this device. Nothing leaves it unless you explicitly turn
on saving data to Apple Health or look up weather data which will need to send the
location of your choosing to the services we use for gathering this information. If you back up
your device, for example to iCloud, the backup includes your Basset Hound data.

There is no account, and the app has no server of its own. In detail:

- **Weather.** If you agree to look it up, the app sends NASA your city's position,
  rounded to a tenth of a degree, and the first and last date it needs. It sends no
  records. Like any website, NASA can see your internet address.
- **Saving moods in Apple Health.** If you turn this on, the moods you log from then on
  are saved there too, with their time. Health may sync them through iCloud, and apps you
  allow in Health can read them.

The app reads Apple Health only when you ask it to, and only what you allow. It does not
send what it reads anywhere.

If you test the app with TestFlight, Apple collects crash logs and how often you use the
app, and shares them with the developer. Apple explains it in
[TestFlight & Privacy](https://www.apple.com/legal/privacy/data/en/test-flight/).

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

Weather comes from the [NASA Langley Research Center's POWER
Project](https://power.larc.nasa.gov/), funded by the NASA Earth Science Division,
under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
