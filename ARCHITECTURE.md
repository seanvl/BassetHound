# How Basset Hound is built

This page is for someone new to the code. It says what each part does, how data
moves through the app, and where to start for common changes.
[BUILDING.md](BUILDING.md) covers building, and
[CONTRIBUTING.md](CONTRIBUTING.md) covers sending a change.

## The layers

| Folder | What is in it | What it may use |
| --- | --- | --- |
| `src/engine` | Reading and checking files, the format of what is saved, and all calculations | Standard C++17 |
| `src/store` | My data: one database with all data and all projects | The engine and SQLite |
| `src/app` | What the screens do, the chart, and reading and writing files on the device | The engine, the store and Qt |
| `src/app/qml` | How the screens look | What `src/app` offers |

Each layer only knows the ones above it in this table. The engine knows nothing
about screens or where files are kept, so it builds and is tested by itself with
`make engine-test`.

## Words used in the code

- **My data** is everything the user imported or logged. Each data set is there once.
- A **project** is a view of some of My data, with settings of its own, and opens on one
  data set, its **main measure**. That is a mood, a number or a yes or no, unless the user
  chooses something else, which can be anything but a note.
- A **data set** is one thing that was recorded, such as mood or hours of sleep. A
  file with five columns next to the dates becomes up to five data sets.
- A **record** is one value with its date, and a time if there is one. The value is
  kept as the text that was in the file.
- A **piece** is something smaller that a figure for a day is made of, such as one stretch of
  sleep. My data keeps the pieces next to the records.
- A **reading** says how to understand those values: the name, the unit, what kind
  of value it is, and how several values on one day become one. Changing a reading
  never changes a record.
- A **memory** is what the user remembers about a stretch of time and did not record. It is
  never a data set, so no calculation can meet one by accident.
- A **recipe** says how data from one source is read and shown, such as when a night starts.
  It is a JSON file that people can read, and holds no code.
- A **draft** is a file that has been read but not saved yet.
- A **medication** is a data set of doses. Each record says how much was taken, or that it
  was skipped. A day without a record is never counted as skipped.
- A **layer** is something shown on the chart with the main measure. It is either a
  data set of the project, or something the app looks up, such as daylight or weather.

## How data moves through the app

**Importing a file**

1. `csv` splits the text into rows and cells.
2. `importer` holds the draft. It finds the dates with `dates`, and guesses what each
   column is with `column`.
3. `importer` checks every row. If one is wrong, nothing is imported, and the app
   says which line it is and how to fix it.
   Several amounts on one date are no mistake. If the same amount is there twice, the
   user says whether that is one or two (`repeatsCount`).
4. `overlap` finds columns that match a data set the user already has, first in the
   project and then in the rest of My data. Records are added to it there.
5. `wizardmodel` asks the questions whose answers make a difference, one at a time
   (`WizardPage.qml`), with the usual answer picked. Without such a question, the chart opens
   right away. From each question the user can go to the tidy-up screen (`TidyPage.qml`) and
   correct every guess there. `tidymodel` runs that screen, with the columns in `columnsmodel`,
   and the questions change the same draft. Nothing in a file is left out.
6. `tidymodel` returns the project with the new data in it, and `appmodel` has
   `projectstore` save it.
7. If the import brought more than fits on the chart, the app asks what to
   show (`ChoosePage.qml`). The data is already saved then, so leaving loses nothing.
8. The chart lists the answers (`WizardAnswers.qml`), and the user can change them there. To
   count only one kind of mood, the project gets a recipe of its own.

**Reading Apple Health**

1. `healthreader` asks the user for permission and reads the records. There is one
   version for iPhone and iPad, in `src/app/ios`, and one for systems without a health
   app.
   Medications need a second question, and one that comes right after another can get lost. So
   the app asks only what it must. Every wait has an end, and the error says what was missing.
2. `health` puts them in a draft, like a file with a column for mood, sleep and steps,
   and one for each medication.
   The recipe `recipes/apple-health.json` says how: which day a night belongs to, whether
   strengths of a medication are joined, and that today, which isn't over, is left out.
   Moods about a day and about a moment are one column. `DataSet::aboutDay` says which
   were about a day, but all of them count the same.
3. The rest is the same as for a file, from step 4. So reading Health again adds only
   what is new.
4. `piecesOf()` gives the stretches of sleep and the hours of steps behind the daily figures.
   Once the import is saved, or at once when checking for new data, My data keeps those too.
   `comparePieces()` decides which old ones give way. Where Health has nothing at
   all anymore, they stay.

**Saving moods in Apple Health**

Only moods that were logged in the app with one of the seven levels are saved there, and only
after the user turned it on. Everything else is only read.

1. `healthsaver` (`App.healthSaver`) gives such an entry a `HealthLink` when it is logged:
   an id, a version and the time zone. The entry is saved in My data first, always.
2. `healthwriter` then saves it. Health keeps the id and the version with the mood, so a
   correction goes there as the next version, and nothing is there twice. There is one
   version for iPhone and iPad, in `src/app/ios`.
3. `saved` in the link says that it is there. Until then it is sent again with the next entry
   and when the app starts. Ids of deleted entries wait in `library.json`, in `leaveHealth`.
4. When Health is read, `appmodel` leaves out the moods with these ids. One that the user
   deleted in Health is a question in the check for new data.

The levels are saved evenly spaced from -1, Very Unpleasant, to 1, Very Pleasant, which is
also what the app counts with.

**Recipes**

1. `recipe` reads the whole file and checks it before any of it is used. A mistake comes with
   its line and how to fix it. A setting the app doesn't know is a mistake too, so nothing in a
   recipe is ignored silently. The same goes for a value the app can't follow yet.
2. `recipes` in `src/app` has the recipe that is built into the app.
3. `recipefolder` looks after the folder that the user can reach. `Built-in` has the recipes of
   the app, for looking at and copying. An update replaces them, and a file that the user changed
   there moves to `My recipes` first. The app adds files to `My recipes`, never deletes one, and
   changes one only when the user saves it on the screen for that. On an iPhone the folder is in Documents, which the Files app shows, so nothing
   else may be saved there. Elsewhere it is next to My data.
4. The checks in `recipe` also list every setting with what it may say. The screen for changing
   a recipe and the list in the guide are made from that, so they can't fall behind. The words
   of the guide are in `recipes/guide.txt`.
5. The name, the kind and so on are saved with the data, so a changed recipe doesn't change
   them. How long a dose counts is not saved: `follow()` takes it from the recipe each time.

**A recipe for one project**

My data keeps the figures that the built-in recipe gives, and a project can see others. A whole
copy of its recipe is in `recipes` in its settings, so changing a file never changes a project.

1. `projectstore` loads the project and has `days` work out what it shows, from the pieces. That
   goes in `DataSet::workedOut`, and `DataSet::shown()` gives it to the chart and the answers.
   It is never saved.
2. What the user logged, corrected or deleted counts in every project. A day from before there
   were pieces keeps its figure, and so does the unit, which belongs to the data.
3. Importing, checking for new data, logging and the list of entries work with `records`, which
   is what is saved. Nothing else may use `workedOut`, or figures of one project would be saved
   for all of them.

`recipesmodel` is the screen for choosing one. It shows the rules that differ and how many days
change, and then uses just the text that it showed. Choices that the user made on other screens
stay where the old and the new recipe say the same. `withChoices()` does the opposite: it writes
those choices into a recipe. Some settings count only for the built-in
recipe so far, such as the names of items, how strengths are joined, the unit, and whether today
is brought in. `countsInProject()` lists them, and the screen says so.

What the app reads from a device, asking before it replaces an entry that a person made, and
writing to a health app are never up to a recipe.

**What the screens talk to**

The screens reach everything through `App`, which is `appmodel`. It holds the
projects, says which screen shows, and is the only one that saves a project. Many
parts are models of their own: `App.list` is the project list (`projectlist`),
`App.tidy` is the tidy-up screen (`tidymodel`), `App.wizard` asks the questions of an import
(`wizardmodel`), and `App.layerList` is everything that
can go on the chart, for the question after an import (`layerlist`). `App.chartList` is the same
for the panel beside the chart (`chartlist`, `ChartPanel.qml`): what is on, and what is not. `App.log` is logging by hand
(`logmodel`), `App.yesNo` is the chart as yes or no (`yesnomodel`), and `App.groups` is
where the user groups their moods (`groupsmodel`). `App.myData` is everything in My data
(`mydatamodel`), and what of it a project can still add. `App.myDataList` is the list on its
screen (`mydatalist`, `MyDataPage.qml`). `App.memory` is what
the user remembers and did not record (`memorymodel`). `App.healthSaver` is described above.

**Managing data**

`datalist` (`App.dataList`) is the list on that screen (`ManagePage.qml`): what the project
holds. It also knows which one is picked. Like `chartlist`, `mydatalist`, `loglist`, `entrylist` and `picklist` (to choose one or several on the import screen and in the questions) it is a `longlist`, which has the
groups that open and close, the search, and the rest that keeps a long list short. `ManageDetails.qml` shows that one, from its column in `columnsmodel`. A
change goes there first, and `AppModel::saveData()` saves it right away. A name that can't
be used is marked and not saved. If a file can't be written, the app says so, and tries the
change again with the next one.

To change several together, the list has boxes to tick (`ManageSeveral.qml`).
`AppModel::changeSeveral()` saves all of it at once or nothing, and keeps the project as it was
for one undo, until something else is saved.

**Logging by hand**

1. `logmodel` runs the screen (`LogPage.qml`, with `LogTile.qml` for the one-tap items,
   `LogThing.qml` for one thing, and `EntryInput.qml` for its answers) and what is in the list of entries (`entrylist`, `EntriesPage.qml`),
   which opens from Manage data. Something new is a yes or a no, unless the user picks more. Its
   `sets()` is the one place that says which data sets there are.
2. `entries` adds, corrects or deletes the record. What was there before moves to
   `replaced`, so a correction or a deletion of an entry never loses it.
3. `appmodel` saves the project. If that fails, nothing changes and the app says so.

An amount on a day that already has a figure for the whole day, or for the same minute, is
a question: add it, or replace what is there.

Data that was imported is logged on its own scale, and `here` in a record says that it was
logged by hand. The source never gets such an entry, except for moods as above, so the screen says so first, unless
the user turned that reminder off. That choice and the one-tap items are in `library.json`.

A span of dates, such as a trip, is one record: its time is the first day, and its text the
last one or `still going`. `spans` turns those into a yes or no for every day. `countDoses()`
in `entries` makes a medication something that is counted. The records keep the doses as
they came, so it can be made a medication again.

**Checking for new data**

1. `checkmodel` runs the screen (`CheckPage.qml`), for what the project has from Apple Health.
   `healthreader` always gives everything Health has, so nothing about the last check is saved.
2. `refresh` compares that with the project. New records are added. What was changed or
   deleted there, or logged here as well, is a question.
   When doses were due and what is archived is saved right away, because it changes no record
   (`applyPlans()`). If Health doesn't answer about that, the rest still comes in and the app says so.
3. The user's answers are not saved either. A value they turned down is in `replaced`, and one
   they kept is marked as `here`, and that is how the next check knows.

To try it without a device, start the app with `--health` and a file like
`tests/health/records.json`. With `--save-health on` the app also saves moods in that file,
so use a copy.

**A scale shown as yes or no**

`asYesNo` in a reading is only a way to look at the data. `kind` stays what the records
are, so the chart over time always has the scale: `chartReading()` is for that chart, and
`layerReading()` for everything that shows yes or no. Going from yes or no to a scale, or
back, never changes a record.

**Showing the chart**

1. `column` turns the records of the main measure into one value a day. `combineChoices`
   says which ways to do that make sense for it, so moods and yes answers are never added
   up. The figures of a day are combined first, and only then turned into a yes or a no.
   A medication, words and spans of dates have no scale, so `measureReading` and `measureDays`
   in `project` make them a yes or no for each day, or the amount taken.
2. `series` puts those days in a row, with gaps where nothing was recorded.
3. `chartlayer` does the same for each layer, and says whether it is drawn as a line,
   bars, yes or no, or words. The values come from a data set, from `daylight`, which
   works them out, or from `weather`, which holds the figures from NASA that
   `weatherlookup` fetched.
4. `measurechart` draws them all, with the layers below the main measure. When the user wants
   it compact, the levels of mood above and below every day on the chart get only a thin strip,
   with stripes and a broken edge. A level between two others always keeps its height, because
   the line can pass through it.
5. `chartsettings` remembers that choice for the device, in `chart-settings.ini` next to My data.
   It is not in a project, and losing it loses no data.
6. `ChartPage.qml` has the answer below the chart, in three columns, two or one. Below 700 wide,
   which is a phone or half of an iPad, the groups of alike days are cards below each other
   (`YesNoGroups.qml`), and the main buttons are in a bar at the bottom.

**Showing the chart as yes or no**

1. `yesno` says which days are a yes. Each thing has a rule for that, such as 7 or
   more, and the suggested one is the middle value.
2. It puts days with the same answers together, and finds the days unlike the rest of
   their group. `PatternDays` and `PatternShare` in `yesno.h` say when a group is
   alike enough for that.
3. `yesnomodel` holds the rows, and `yesnochart` draws them. `yesnotext` has the words.
   `comparisons` in the model has each row against the first one, whatever the others say.

**Showing moods in the user's own groups**

1. `groups` holds what a group is: a name, and the lowest of the seven levels in it. It
   splits and joins them, and says which one a mood is in.
2. `groupsmodel` runs the screen for that (`GroupsDialog.qml`), and saves the groups in
   the reading of the data set. No record changes.
3. `measurechart` draws a line for each group instead of the seven levels. The answer
   still compares the exact moods, and only its bars follow the groups.

**Answering whether two things go together**

1. `link` matches the days that have both values, and works out the correlation and
   how sure it is. Two things that change slowly often move together by chance, so days
   that are much like the day before count for less. What only passes without that is
   `MayBeChance`, and the app says so.
2. `words` turns that into plain sentences, and `answertext` adds the figures and
   how they were worked out.

**Medications**

1. `medication` in the engine reads the doses and works out how long each dose was taken,
   which doses were skipped, and which days have no record.
2. `measurechart` draws those below the chart, and `medicationtext` compares the measure
   when it was taken and not taken, at each dose, around skipped doses and by days since a dose. It says what happened, never why.
3. `takenDays()` decides which days count as taken, also for the yes or no view. A dose counts
   until the next one is due. One that is taken about once a week (every 6 to 8 days) also counts
   through one skipped or missed dose, and stops when the second in a row is due. The skip itself
   stays in the records and on the chart. `weeklyLastsThroughOneMissed` in a recipe turns that off.
   When a dose was due comes from the source, if it says so: `plan` under `medication` in the
   reading. Apple Health has a record for every planned dose, also for one that nobody marked.
   `nextDue()` goes by those days, so a late dose doesn't move the next one. Without a plan, the
   usual time between the doses counts. A medication that is only taken when needed has no due
   days: a dose counts for its own day and nothing is missed, unless it is taken like clockwork.
   `archived` in the plan says that the user put it away in Health. No screen shows that yet.
4. Whether the chart shows each dose apart is `byDose`, under `medication` in the reading.
   Until the user chooses, it shows taken or not. `unmarked` there is what the user said about
   days without a record.
5. `splitMedicationName()` takes the strength off a name, because a health app keeps each
   strength as a medication of its own. How much a dose of a liquid was is only known when the
   name says that it is all taken at once, as with a prefilled pen.
6. `afterdose` matches each mood that has a time with the last dose taken before it, and groups
   them by the amount of that dose. Morning doses and later ones are never compared. What
   matches no dose is counted with the reason. How many hours count, and when the morning ends,
   are `after` under `medication` in the reading, for one project.

In what is saved, a medication is a `category` that has `medication` next to it, so an older
app shows it as words and loses nothing.

**Data from memory**

1. `memorymodel` runs its screens (`MemoryPage.qml`, with `MemoryForm.qml`), and saves what
   the user writes down in `Project::memories`, apart from the data sets.
2. `MemoryRows.qml` shows it as a striped band under the chart, always marked "From memory".
   One that is still going ends on the day when the user last said so. The screen for
   logging asks whether it is still true.
3. It is background only. `matchMemory()` in the engine is the one place that compares it,
   after the user read a warning and ticked a box. That counts one of them, in one answer.
   `memorymodel` forgets it when another screen shows, and never saves it.
4. Days with records of the same thing are left out there, because records are always used
   instead of memory. The other days are days the user said nothing about, not a no.
   `memorytext` has the words of that answer.

In My data each is a note with `fromMemory` in its facts and one record: the words, the first
day, and the last one in `until`. An app that doesn't know about memory would show an ordinary
note, so the first one that is saved raises the format of the database.
Deleting one keeps it in the database, so it can come back. Only "Delete for good" in
My data erases it.

**Saving**

All data and all projects are in one SQLite database, `my-data/my-data.db`. What is saved
of a data set is in two parts, and `project` writes and reads both as JSON:

| Part | What is in it | Who it counts for |
| --- | --- | --- |
| Facts (`factsOf`) | Name, unit, kind, scale, where it came from, what a day without a record means, when a medication was due | Every project |
| Use (`useOf`) | How a day's values are combined, what counts as yes, groups, whether doses are apart, whether it is left out | One project |

1. Each open project has its data sets whole, facts, use and records, so the screens and the
   calculations need to know nothing about sharing.
2. `appmodel` changes a copy and gives it to `projectstore`, which compares it with what was
   there, record by record, and has `store` save the difference. Either all of it is saved
   or none of it.
3. `projectstore` then reads the changed data again for every other project that uses it.

Taking data out of a project leaves it in My data, and so does deleting a project. A deleted
project can come back for 30 days. Only `ProjectStore::erase()` deletes data. It is final,
also for the app's own copies, so the user has to type a phrase first.

The pieces are in a table of their own, and one that gave way is only marked as gone. That
table is made when there is something for it, and raises the format of the database then, so
that an older app doesn't try to delete data that has pieces.

Next to the database are up to five daily copies, in `copies`. If the database can't be
read, the app says so and offers the newest copy. How the projects are arranged in folders
is in `library.json`, handled by `library`. Versions before My data had a file for each
project, in `projects`. The app leaves those alone and says so once.

[BUILDING.md](BUILDING.md#rules-for-the-code) has the rules that keep saved data safe. Read
them before you change what is saved. `store.h` says what the store promises, and
`src/store/tests` checks that by stopping it halfway, filling the disk and damaging files.

The `layers` of a project are what is on its chart, from top to bottom. A data set is
in there as `data:` and its id. An older app keeps such an entry, but does not show it.

`view` is how the chart was last shown, `groups` in a data set are the user's own groups
of moods, and `yesRules` what counts as yes for daylight
and weather. For a data set that rule is `yes` in its reading, next to `entry`, which
says how it is logged. A scale shown as yes or no is saved with the kind `yes-no` and the
scale as `detail`. `loggedHere` lists the entries made by hand in imported data. Older apps
keep all of these without using them.

## Where to start for a change

| To change | Look in |
| --- | --- |
| How a CSV file is split up | `src/engine/csv.cpp` |
| Which dates and times are understood | `src/engine/dates.cpp` |
| How the app guesses what a column is | `src/engine/column.cpp` |
| What makes a file or row wrong, and what the app says about it | `src/engine/importer.cpp` |
| What is read from Apple Health | `src/app/ios/healthreader.mm`, `recipes/apple-health.json` for the rules, and `src/engine/health.cpp` for how they are followed |
| What is saved in Apple Health | `src/app/healthsaver.cpp`, and `src/app/ios/healthwriter.mm` for how |
| What a recipe can say, and what the app says about a mistake in it | `src/engine/recipe.cpp` |
| Comparing, copying and changing recipes | `src/engine/recipefile.cpp` |
| The Recipes folder, and the screen for choosing one | `src/app/recipefolder.cpp`, and `src/app/recipesmodel.cpp` for the screen |
| How days are worked out from pieces, also for one project | `src/engine/days.cpp` |
| The pieces behind a figure for a day, and which of them give way | `src/engine/pieces.cpp` |
| How new data is matched with saved data | `src/engine/overlap.cpp` |
| When a link counts as a link | `src/engine/link.cpp` |
| What is saved of a data set and of a project | `src/engine/project.cpp`, and `src/store/store.cpp` for the database |
| Which data a project uses, and deleting data | `src/app/projectstore.cpp`, and `src/app/mydatamodel.cpp` for the screen |
| How the chart looks | `src/app/measurechart.cpp`, and `src/app/qml/ChartPage.qml` for what is around it |
| The project list, its folders and its search | `src/app/projectlist.cpp` |
| The tidy-up screen and importing | `src/app/tidymodel.cpp` |
| The questions of an import, and when each one is asked | `src/app/wizardmodel.cpp` |
| How many columns are put in groups by their names | `src/engine/names.cpp` |
| What the app says about an import | `src/app/importtext.cpp`, and `importer.cpp` for each mistake |
| What the app says about whether two things go together | `src/app/answertext.cpp` and `src/engine/words.cpp` |
| Types, timings and the operations they allow, which the screens don't use yet | `src/engine/operations.cpp` |
| IDs that records have in their source, which the import doesn't use yet | `src/engine/recordid.cpp` |
| What counts as yes, and which days are unlike their group | `src/engine/yesno.cpp` |
| The view as yes or no | `src/app/yesnomodel.cpp`, and `yesnochart.cpp` for how it looks |
| Doses, skipped doses and how a medication is compared | `src/engine/medication.cpp`, and `src/app/medicationtext.cpp` for the words |
| Moods in the hours after a dose | `src/engine/afterdose.cpp`, and `src/app/medicationtext.cpp` for the words |
| Moods in the user's own groups | `src/engine/groups.cpp`, and `src/app/groupsmodel.cpp` for the screen |
| Logging by hand | `src/app/logmodel.cpp`, and `src/engine/entries.cpp` for what it does to the records |
| Data from memory | `src/app/memorymodel.cpp`, and `src/engine/memory.cpp` for what is compared |
| The name, unit and hint of a layer | `src/app/layertext.cpp` |
| The groups of medications, and when a long list is cut short or split by letter | `src/app/longlist.cpp` |
| The groups in the list on Manage data | `src/app/datalist.cpp` |
| The groups in "Show on chart" | `src/app/chartlist.cpp` |
| The groups and the order in My data | `src/app/mydatalist.cpp` |
| The groups and the order in "Everything you track" on Log | `src/app/loglist.cpp` |
| The months, years and decades in the list of entries | `src/app/entrylist.cpp` |
| What is on Log for one tap, and how many answers are buttons | `src/app/logmodel.cpp` |
| What can go on the chart, what comes ticked after an import | `src/app/layerlist.cpp` |
| How the values of a layer are shown | `src/app/chartlayer.cpp` |
| Asking NASA for weather | `src/app/weatherlookup.cpp`, and `src/engine/weather.cpp` for reading the reply |
| Which screen shows, opening projects, and what is on the chart | `src/app/appmodel.cpp` |
| Scrolling with a trackpad or mouse on an iPad | `src/app/trackpad.cpp` |
| Making room for the keyboard on a phone or tablet | `src/app/keyboard.cpp`, `src/app/ios/keyboardwatch.mm` for where it is, and `src/app/qml/Sheet.qml` for the windows over a page |
| How one screen looks | the file named after it in `src/app/qml` |

## Tests

- `src/engine/tests` checks reading, saving and calculating, without Qt. There is one
  file for each subject.
- `src/store/tests` checks that saved data stays safe.
- `tests/test_projects.cpp`, `test_mydata.cpp`, `test_import.cpp`, `test_layers.cpp`,
  `test_log.cpp`, `test_medication.cpp`, `test_memory.cpp`, `test_yesno.cpp` and `test_groups.cpp` check what the screens do, without
  drawing them.
- `tests/CMakeLists.txt` also starts the real app, once for each screen, and fails if
  a screen gives a warning. The pictures are in `build/linux/tests` on Linux.

`make test` runs all of them.
