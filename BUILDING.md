# Building Basset Hound

The build uses CMake, with a small `Makefile` on top. `make help` lists the
commands.

## Linux

You need Qt 6.4 or newer, CMake 3.21 or newer, SQLite 3.24 or newer, and a C++ compiler.

Ubuntu 24.04, Kubuntu 24.04 and other systems based on them:

```
sudo apt install build-essential cmake ninja-build libgl1-mesa-dev libsqlite3-dev \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools \
  qml6-module-qtquick qml6-module-qtquick-window \
  qml6-module-qtquick-controls qml6-module-qtquick-templates \
  qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
  qml6-module-qt-labs-folderlistmodel \
  qml6-module-qtqml qml6-module-qtqml-workerscript
```

On other systems, install the development packages for Qt Base, Qt
Declarative and SQLite. The automatic builds only check Ubuntu 24.04. These should work:

```
sudo dnf install gcc-c++ make cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel sqlite-devel   # Fedora
sudo pacman -S base-devel cmake ninja qt6-base qt6-declarative sqlite                # Arch
```

Then:

```
git clone https://github.com/seanvl/BassetHound.git
cd BassetHound
make        # build
make run    # build and start the app
make test   # build and run the tests
```

The app ends up at `build/linux/src/app/bassethound`. `make clean` deletes
everything that was built.

Ninja is optional, but without it `make` compiles the screens again every time,
even when nothing has changed. If you built the app before you installed Ninja, run
`make clean` once to start using it.

The build compiles as many files at once as your processors and free memory allow.
If memory still runs low, `make run JOBS=1` compiles one at a time.

To use a Qt that is not the system one, add its folder:
`make QT=~/Qt/6.11.3/gcc_64`.

## Try it

The files in `samples` are made up. `tools/make_samples.py` writes them, and the
made-up weather in `tests`.

| File | What it shows |
| --- | --- |
| `mood-and-sleep.csv` | A year of mood, sleep, coffee and notes |
| `mood-with-mistakes.csv` | How the app refuses a file with mistakes in it |
| `house-log.csv` | Columns that the app has to guess at |
| `spending.csv` | Several amounts on one date, once the same amount twice |
| `house-log-later.csv` | The same log a month later, to import into the same project |
| `home-sensors.csv` | A file with 40 columns, to see how the app copes with a lot at once |
| `medication.csv` | Two medications, one at three doses, with skipped doses and days without a record |
| `two-dates.csv` | Two date columns, so the app asks which one to use |
| `unclear-dates.csv` | Dates that can be read two ways |

To see how the app copes with many projects, let it make up to 500 of them (run
`make test` once first, which builds `make_data`):

```
tools/make_projects.py /tmp/many 500
build/linux/tests/make_data /tmp/many /tmp/many-data
build/linux/src/app/bassethound --data /tmp/many-data
```

The app keeps everything in `~/.local/share/Basset Hound/my-data`, and recipes in `Recipes` next
to it. To leave them alone
while testing, name another folder:
`build/linux/src/app/bassethound --data /tmp/basset`. `--help` lists the other
options.

To start without any earlier data, such as when you switch between versions:

```
make run FRESH=1
```

Each time, this empties `build/fresh-data` and keeps the projects there. Your own
projects are never read, changed or deleted, and plain `make run` shows them again.
On a Mac, those are in `~/Library/Application Support/Basset Hound`.

## Mac

Install Xcode, CMake and Qt 6.11.3 for macOS, then:

```
make mac QT=~/Qt/6.11.3/macos
make run QT=~/Qt/6.11.3/macos
```

## iPhone and iPad

This needs a Mac with Xcode, CMake, and Qt 6.11.3 for both macOS and iOS:

```
make ios QT=~/Qt/6.11.3/macos QT_IOS=~/Qt/6.11.3/ios
```

Qt writes the Xcode project into `build/ios`, so nobody edits or keeps one by
hand. The result is unsigned, which proves that the app builds but can't be put
on a phone.

### Put it on your own iPhone or iPad

A free Apple Account is enough, and Apple Health works with it.

1. In Xcode, open Settings, then Accounts, and add your Apple Account.
2. Connect the phone with a cable, unlock it, and tap Trust.
3. Run this. It opens the app's project in Xcode:

   ```
   make iphone QT=~/Qt/6.11.3/macos QT_IOS=~/Qt/6.11.3/ios
   ```

4. At the top of the Xcode window, choose **bassethound** and your phone.
5. Click BassetHound at the top of the list on the left, then the bassethound target, then
   Signing & Capabilities. If no team is chosen, choose yours.
6. Press the Run button. The first time, the phone asks for two things: turning on
   Developer Mode (Settings, Privacy & Security), and trusting you as the developer
   (Settings, General, VPN & Device Management).

With a free account, the app stops opening after 7 days. Press Run in Xcode again, and
it opens with everything still there. **Don't delete the app from the phone: that deletes
its projects too.**

#### After joining the Apple Developer Program

With a paid membership, an app that you install with Xcode isn't limited to 7 days. Apple
ties an app's ID to the team that used it first, and a membership is another team than the
free one. So use a new ID once:

1. In Xcode, open Settings, then Accounts, and check that your account lists the new team.
   If it doesn't, remove the account there and add it again.
2. Run this with an ID that nobody used before, and the same one every time. The team that
   publishes Basset Hound uses the ID below. Then a later version from TestFlight goes over
   this one, and what is in it stays. Anyone else needs an ID of their own:

   ```
   make iphone APP_ID=io.github.seanvl.bassethound QT=~/Qt/6.11.3/macos QT_IOS=~/Qt/6.11.3/ios
   ```

3. Under Signing & Capabilities, choose the team that doesn't say Personal Team, and press Run.

This installs a second app, which starts empty. Your projects stay in the first one until
you delete it.

#### Which ID it has

Without `APP_ID`, this copy has an ID of its own, ending in `.test`. The one from the
App Store will be a separate app that doesn't see its projects.

`make ios-sim` builds for the iPhone simulator. Qt's simulator libraries are
Intel only, so a Mac with Apple silicon also needs Rosetta and
[Apple's universal simulator](https://doc.qt.io/qt-6/ios.html).

## Automatic builds

GitHub builds every pull request, and every change to `main`, for Linux, Mac,
iPhone and iPad. It also starts the app on a simulated iPhone. Each run keeps
pictures of the app, listed under "Artifacts" on the run's page.

## Sending a version to TestFlight

GitHub can build the app and send it to TestFlight, so no Mac is needed. Only somebody who
can change this repository can start it, by hand, from `main`. It needs a membership in the
Apple Developer Program. Set it up once:

1. On [developer.apple.com](https://developer.apple.com/account/resources/identifiers/list),
   register the app ID `io.github.seanvl.bassethound` with HealthKit ticked. Xcode has
   done that already if you installed the app with this ID.
2. In [App Store Connect](https://appstoreconnect.apple.com/apps), add a new iOS app with
   that ID. Under TestFlight, make a group for internal testing with automatic distribution,
   and add yourself.
3. There, under Users and Access, Integrations, make a team key with the role Admin. Apple
   lets no other role sign this way. Download it. That works only once.
4. In this repository on GitHub, under Settings, Environments, make one called `testflight`,
   and let only the branch `main` use it. Add four secrets to it: `APPLE_KEY` (the whole text
   of the file), `APPLE_KEY_ID`, `APPLE_ISSUER_ID` (both are next to the key), and
   `APPLE_TEAM_ID` (under Membership details on developer.apple.com).

**The key can do anything in the Apple account.** Never put it in a file of this repository,
and delete it in App Store Connect when it is no longer needed.

To send a version, open Actions, TestFlight, Run workflow.

## Rules for the code

- Use only Qt modules that free Qt offers under the LGPL. Qt Graphs, Qt Charts
  and Qt Data Visualization are GPL-only, so the app draws its own charts.
- `src/engine` holds everything that is not a screen: reading and checking files,
  the format of what is saved, and all calculations. It is standard C++17, which
  keeps it fast and quick to test: `make engine-test` builds and tests it by
  itself. It does not use Qt today. Qt is allowed there where it clearly makes the
  code better, but then `make engine-test` and its automatic builds need Qt too.
  `src/app` holds the chart and what the screens do, and `src/app/qml` holds the
  screens. [ARCHITECTURE.md](ARCHITECTURE.md) has more.
- My data keeps every value as it was written in the imported file. How a
  value is read can change later, but the value itself never does. A value that an
  import replaces moves to the data set's `replaced` list.
- Only `src/store` knows the database. Everything one step of the user changes is saved
  together, or not at all.
- What is true of the data goes in `factsOf()` and counts in every project. How one project
  looks at it goes in `useOf()`.
- Folders, favorites and the date a project was last opened are in `library.json`,
  apart from the projects. If that file is lost, every project is still listed.
- Import errors say what is wrong, where, and how to fix it. The import log must
  never hold values from a file.
- Saving never drops what a newer app put there: names that
  `src/engine/project.cpp` does not list are written back as they were. When you add
  a name, add it to its list there. When you change what an existing name means, or
  what a record holds, raise `Format` in `src/store/store.cpp`, so that older apps leave the database alone.
- A rule about one source of data belongs in its recipe, in `recipes`, and not in the code.
  `src/engine/recipe.cpp` accepts only what the app really follows.
- `src/app/healthreader.h` and `src/app/healthwriter.h` are the only ways to a health app.
  The writer saves only moods logged in the app, and only after the user turned that on.
  Tests use made-up records, and never write to the file in `tests/health`.
- Keep Apple-only code and settings separate, so that Windows and Android stay
  possible.
- Only `src/app/weatherlookup.cpp` goes online, and only after the user agreed.
  Tests never ask NASA: `--weather tests/made-up-weather.json` starts the app with
  made-up weather.
- What the app says about privacy has to stay true. When something new can leave the device,
  change it in `README.md`, `ProjectsPage.qml` and the texts for Apple Health in
  `src/app/CMakeLists.txt`.
- The repository is public. Use made-up data only.
