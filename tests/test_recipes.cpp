// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "appmodel.h"
#include "convert.h"
#include "days.h"
#include "recipes.h"
#include "recipetext.h"

#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QTest>

using namespace basset;

namespace {
struct MadeUp : HealthReader
{
    void start(Kinds) override {}
};

QByteArray builtIn()
{
    QFile file(QStringLiteral(":/recipes/apple-health.json"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QByteArray nights()
{
    return builtIn().replace("basset-hound/apple-health", "example/nights")
        .replace("\"name\": \"Apple Health\"", "\"name\": \"Nights\"").replace("\"18:00\"", "\"20:00\"");
}

void write(const QString &path, const QByteArray &text)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Two nights. The first one starts at 7 PM and ends at 3 AM.
void bringIn(AppModel &app)
{
    HealthRecords records;
    records.today = Day(20003);
    const auto at = [](int day, int hour) { return HealthRecords::Moment{(day * 24LL + hour) * 3'600'000, 0}; };
    records.sleep = {{at(20000, 19), at(20001, 3)}, {at(20001, 23), at(20002, 6)}};
    auto made = std::make_unique<MadeUp>();
    MadeUp *health = made.get();
    app.setHealth(std::move(made));
    app.createProject(QStringLiteral("Mine"));
    app.importHealth(false, true, false);
    emit health->finished(records, {});
    QVERIFY(app.finishTidy());
    app.finishChoosing();
}

QString days(const AppModel &app)
{
    QString text;
    for (const Record &record : app.mainMeasure()->shown())
        text += QStringLiteral("%1=%2 ").arg(record.when.day.number() - 20000).arg(toQt(record.text));
    return text;
}

QVariantMap file(AppModel &app, const QString &key)
{
    for (const QVariant &file : app.recipes()->files()) {
        if (file.toMap()[QStringLiteral("key")] == key)
            return file.toMap();
    }
    return {};
}

const QString BuiltIn = QStringLiteral("Built-in/apple-health.json");
const QString Nights = QStringLiteral("My recipes/nights.json");
}

class TestRecipes : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void theFolder()
    {
        QTemporaryDir place;
        const QDir folder(place.filePath(QStringLiteral("Recipes")));
        RecipeFolder recipes(folder.path());
        QCOMPARE(recipes.prepare(), QString());
        QCOMPARE(read(folder.filePath(BuiltIn)), builtIn());
        QCOMPARE(recipes.files().size(), 1);

        // What an older app wrote gives way.
        write(folder.filePath(BuiltIn), "old");
        write(folder.filePath(QStringLiteral("Built-in/.written")),
              QCryptographicHash::hash("old", QCryptographicHash::Sha256).toHex());
        QCOMPARE(recipes.prepare(), QString());
        QCOMPARE(read(folder.filePath(BuiltIn)), builtIn());
        QCOMPARE(recipes.files().size(), 1);

        // What the user changed there is kept, each time.
        write(folder.filePath(BuiltIn), "mine");
        QCOMPARE(recipes.prepare(), QString());
        write(folder.filePath(BuiltIn), "mine too");
        QCOMPARE(recipes.prepare(), QString());
        QCOMPARE(read(folder.filePath(BuiltIn)), builtIn());
        QCOMPARE(read(folder.filePath(QStringLiteral("My recipes/apple-health, changed.json"))), QByteArray("mine"));
        QCOMPARE(read(folder.filePath(QStringLiteral("My recipes/apple-health, changed 2.json"))), QByteArray("mine too"));

        // Nothing is ever written over.
        QCOMPARE(recipes.add(QStringLiteral("apple-health, changed"), "new"), QString());
        QCOMPARE(read(folder.filePath(QStringLiteral("My recipes/apple-health, changed.json"))), QByteArray("mine"));

        write(place.filePath(QStringLiteral("file")), "in the way");
        QVERIFY(!RecipeFolder(place.filePath(QStringLiteral("file"))).prepare().isEmpty());
        QCOMPARE(RecipeFolder::fileName(QStringLiteral(" ../a/b: c ")), QStringLiteral("a b c"));
        QCOMPARE(RecipeFolder::fileName(QStringLiteral("../..")), QString());
    }

    void chooseOne()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        bringIn(app);
        QCOMPARE(days(app), QStringLiteral("1=8 2=7 "));
        app.editData();
        app.showRecipes();
        QCOMPARE(app.page(), QStringLiteral("recipes"));
        RecipesModel *recipes = app.recipes();
        QCOMPARE(recipes->problem(), QString());
        QVERIFY(file(app, BuiltIn)[QStringLiteral("isUsed")].toBool());

        const QDir folder(place.filePath(QStringLiteral("Recipes")));
        write(folder.filePath(Nights), nights());
        recipes->look();
        recipes->choose(Nights);
        QCOMPARE(recipes->chosen()[QStringLiteral("changes")].toStringList(),
                 QStringList(QStringLiteral("Sleep, a day starts at: 20:00 instead of 18:00")));
        QCOMPARE(recipes->chosen()[QStringLiteral("days")].toStringList(),
                 QStringList(QStringLiteral("Sleep: 2 of 3 days change")));
        QCOMPARE(days(app), QStringLiteral("1=8 2=7 ")); // only a look

        // What the user saw counts, whatever happens to the file.
        write(folder.filePath(Nights), "broken");
        recipes->use();
        QCOMPARE(days(app), QStringLiteral("0=8 2=7 "));
        QCOMPARE(app.mainMeasure()->records[0].when.day, Day(20001));
        recipes->look();
        QVERIFY(!recipes->current()[QStringLiteral("hasFile")].toBool());
        QCOMPARE(file(app, Nights)[QStringLiteral("mistakes")].toStringList().size(), 1);
        recipes->choose(Nights);
        QCOMPARE(recipes->chosen()[QStringLiteral("key")].toString(), QString());

        recipes->undo();
        QVERIFY(!recipes->canUndo());
        QCOMPARE(days(app), QStringLiteral("1=8 2=7 "));
        QVERIFY(file(app, BuiltIn)[QStringLiteral("isUsed")].toBool());

        // A changed file counts after it is chosen again, and the app says that it differs.
        write(folder.filePath(Nights), nights());
        recipes->look();
        recipes->choose(Nights);
        recipes->use();
        write(folder.filePath(Nights), nights().replace("\"20:00\"", "\"18:30\""));
        recipes->look();
        QCOMPARE(days(app), QStringLiteral("0=8 2=7 "));
        QCOMPARE(file(app, Nights)[QStringLiteral("state")].toString(),
                 QStringLiteral("This project uses another version of it."));
        recipes->choose(BuiltIn);
        recipes->use();
        QCOMPARE(days(app), QStringLiteral("1=8 2=7 "));
        QVERIFY(app.recipes()->hasChanged());
        app.leaveRecipes();
        QCOMPARE(app.page(), QStringLiteral("tidy"));
    }

    void makeACopy()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        bringIn(app);
        app.showRecipes();
        RecipesModel *recipes = app.recipes();
        QVERIFY(!recipes->copy(BuiltIn, QStringLiteral(" / ")).isEmpty());
        QVERIFY(!recipes->copy(BuiltIn, QStringLiteral("apple health")).isEmpty()); // that is taken
        QCOMPARE(recipes->copy(BuiltIn, QStringLiteral("My nights")), QString());
        const QString mine = QStringLiteral("My recipes/My nights.json");
        QCOMPARE(file(app, mine)[QStringLiteral("name")].toString(), QStringLiteral("My nights"));
        QCOMPARE(file(app, mine)[QStringLiteral("mistakes")].toStringList(), QStringList());
        QVERIFY(!recipes->copy(BuiltIn, QStringLiteral("my NIGHTS")).isEmpty());
        recipes->choose(mine);
        QCOMPARE(recipes->chosen()[QStringLiteral("changes")].toStringList(), QStringList());

        // The one in use can be saved when its file is gone.
        QVERIFY(app.useRecipe(nights()).isEmpty());
        QVERIFY(!recipes->current()[QStringLiteral("hasFile")].toBool());
        QCOMPARE(recipes->copy({}, QStringLiteral("Found again")), QString());
        recipes->choose(QStringLiteral("My recipes/Found again.json"));
        QCOMPARE(recipes->chosen()[QStringLiteral("changes")].toStringList(), QStringList());
    }

    void changeOne()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        bringIn(app);
        app.showRecipes();
        RecipesModel *recipes = app.recipes();
        recipes->edit(BuiltIn); // only the user's own
        QCOMPARE(recipes->editing()[QStringLiteral("key")].toString(), QString());
        const QString path = place.filePath(QStringLiteral("Recipes/")) + Nights;
        write(path, nights());
        recipes->look();
        recipes->edit(Nights);
        QCOMPARE(recipes->editingItems().size(), 4);
        const QString sleep = QStringLiteral("Sleep");
        recipes->enter(sleep, QStringLiteral("workOut.dayStartsAt"), QStringLiteral("25:00"));
        QVERIFY(!recipes->editing()[QStringLiteral("error")].toString().isEmpty());
        QVERIFY(!recipes->saveEdited());
        QCOMPARE(read(path), nights());
        recipes->enter(sleep, QStringLiteral("workOut.dayStartsAt"), QStringLiteral("21:00"));
        recipes->enter(sleep, QStringLiteral("workOut.leaveOut"), QStringLiteral("awake"));
        recipes->enter(sleep, QStringLiteral("show.yes.value"), QStringLiteral("7.5"));
        recipes->enter(QStringLiteral("Mood"), QStringLiteral("show.yes.name"), QStringLiteral("My \"best\" days"));
        QCOMPARE(recipes->editing()[QStringLiteral("error")].toString(), QString());
        QCOMPARE(read(path), nights());
        QVERIFY(recipes->saveEdited());
        // Only those values are different, and the version is the next one.
        const QByteArray wanted = nights().replace("\"version\": 1", "\"version\": 2").replace("20:00", "21:00")
            .replace("[\"in bed\", \"awake\"]", "[\"awake\"]")
            .replace("\"name\": \"Good days\", \"when\"", "\"name\": \"My \\\"best\\\" days\", \"when\"");
        QByteArray there = read(path);
        QCOMPARE(there.count("7.5"), 1);
        QCOMPARE(there.replace("7.5", "\"the middle of your own days\""), wanted);
        QCOMPARE(recipes->chosen()[QStringLiteral("key")].toString(), Nights); // what it would do

        // Without a change the file isn't written. And what someone else wrote is never lost.
        recipes->edit(Nights);
        QVERIFY(recipes->saveEdited());
        QVERIFY(read(path).contains("\"version\": 2"));
        recipes->edit(Nights);
        recipes->enter(sleep, QStringLiteral("workOut.decimals"), QStringLiteral("1"));
        write(path, "someone else's");
        QVERIFY(!recipes->saveEdited());
        QCOMPARE(read(path), QByteArray("someone else's"));
    }

    void saveChoices()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        bringIn(app);
        app.showRecipes();
        RecipesModel *recipes = app.recipes();
        QCOMPARE(recipes->choices(), QStringList());
        QVERIFY(app.useRecipe(builtIn().replace("\"as\": \"number\"", "\"as\": \"yes or no\"")).isEmpty());
        QCOMPARE(recipes->choices(), QStringList()); // that is in its recipe
        QVERIFY(app.useRecipe(builtIn()).isEmpty());
        Project project;
        project.dataSets = {*app.mainMeasure()};
        project.dataSets[0].reading.yes.from = 7.5;
        project.dataSets.emplace_back();
        DataSet &mood = project.dataSets.back();
        mood.source = "Apple Health";
        mood.column = "Mood";
        mood.reading.kind = Kind::Mood;
        mood.reading.asYesNo = true;
        mood.reading.combine = Combine::Highest;
        mood.reading.yes.from = 2;
        mood.reading.yes.no = "Other days";
        mood.reading.groups = {{"Up", 2}, {"Down", -3}};
        // What is written down and read again shows everything in the same way.
        const auto file = Json::read(withChoices(builtIn().toStdString(), project));
        QVERIFY(file.has_value());
        QCOMPARE(mistakesIn(QByteArray::fromStdString(file->write())), QStringList());
        Project other = project;
        for (DataSet &set : other.dataSets) {
            const Kind kind = set.reading.kind;
            set.reading = {};
            set.reading.kind = kind;
            set.reading.asYesNo = kind == Kind::Mood;
        }
        other = withRecipe(other, *file);
        QCOMPARE(other.dataSets[0].reading.yes.from, std::optional<double>(7.5));
        const Reading &read = other.dataSets[1].reading;
        QVERIFY(read.combine == Combine::Highest && read.asYesNo);
        QCOMPARE(read.yes.from, std::optional<double>(2));
        QCOMPARE(read.yes.no, std::string("Other days"));
        QCOMPARE(read.groups.size(), size_t(2));
        QCOMPARE(read.groups[0].name, std::string("Up"));

        QTemporaryDir folder;
        RecipesModel screen(folder.path(), {[&] { return &project; }, [](const Project &) { return true; }, [](Project &) {}});
        screen.open();
        const QStringList choices = screen.choices();
        QCOMPARE(choices.size(), 5);
        QVERIFY(!screen.saveChoices(QStringLiteral("Apple Health")).isEmpty());
        QCOMPARE(screen.saveChoices(QStringLiteral("As I like it")), QString());
        screen.choose(QStringLiteral("My recipes/As I like it.json"));
        QCOMPARE(screen.chosen()[QStringLiteral("changes")].toStringList(), choices);
    }

    void theGuide()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        QCOMPARE(app.recipes()->guide()[0].toMap()[QStringLiteral("title")].toString(),
                 QStringLiteral("How to make your own recipe"));
        QVERIFY(RecipeFolder::guide().contains(QStringLiteral("workOut.overlaps: \"count once\" or \"add up\"")));
        QVERIFY(RecipeFolder::guide().contains(QStringLiteral("workOut.today*")));
    }

    // Without the smaller pieces there is nothing to work out, and the app says what helps.
    void olderData()
    {
        Project project;
        project.dataSets.resize(1);
        DataSet &sleep = project.dataSets[0];
        sleep.id = "sleep";
        sleep.source = "Apple Health";
        sleep.column = "Sleep";
        sleep.reading.name = "Sleep";
        sleep.records = {{{Day(20001)}, "7.0"}, {{Day(20002)}, "7.25"}};
        QTemporaryDir place;
        RecipesModel recipes(place.path(), {[&] { return &project; }, [](const Project &) { return true; },
                                            [](Project &changed) {
                                                std::vector<RecipeMistake> mistakes;
                                                const Json *own = ownRecipe(changed, "Apple Health");
                                                for (DataSet &set : changed.dataSets) {
                                                    if (own)
                                                        workOut(set, {}, {}, *Recipe::read(own->write(), mistakes), healthRecipe());
                                                }
                                            }});
        recipes.open();
        write(place.filePath(Nights), nights());
        recipes.look();
        recipes.choose(Nights);
        QCOMPARE(recipes.chosen()[QStringLiteral("days")].toStringList(), QStringList());
        QVERIFY(recipes.chosen()[QStringLiteral("hint")].toString().contains(QStringLiteral("Check for new data")));
        write(place.filePath(Nights), builtIn().replace("\"decimals\": 2", "\"decimals\": 1"));
        recipes.look();
        recipes.choose(Nights);
        QCOMPARE(recipes.chosen()[QStringLiteral("days")].toStringList(),
                 QStringList(QStringLiteral("Sleep: 1 of 2 days change")));
    }

    // What the user chose on the screens stays where both recipes say the same.
    void ownChoicesStay()
    {
        Project project;
        project.dataSets.resize(1);
        DataSet &mood = project.dataSets[0];
        mood.source = "Apple Health";
        mood.column = "Mood";
        mood.reading.kind = Kind::Mood;
        mood.reading.yes.from = 2;
        mood.reading.combine = Combine::Lowest;
        const auto with = [&](const QByteArray &text) {
            return withRecipe(project, *Json::read(text.toStdString())).dataSets[0].reading;
        };
        QCOMPARE(with(nights()).yes.from, std::optional<double>(2));
        QVERIFY(with(nights()).combine == Combine::Lowest);
        const Reading changed = with(builtIn().replace("\"severalInOneDay\": \"average\"", "\"severalInOneDay\": \"highest\""));
        QVERIFY(changed.combine == Combine::Highest);
        QCOMPARE(changed.yes.from, std::optional<double>(2));
    }

    // A recipe can say what the chart opens on, and the way back leads to the old one.
    void whatItOpensOn()
    {
        Project project;
        for (const char *column : {"Mood", "Sleep", "Steps"}) {
            DataSet &set = project.dataSets.emplace_back();
            set.id = set.column = column;
            set.source = "Apple Health";
            set.reading.kind = set.id == "Mood" ? Kind::Mood : Kind::Number;
        }
        const auto with = [](const Project &before, const QByteArray &text) {
            return withRecipe(before, *Json::read(text.toStdString()));
        };
        const auto opensOn = [](const char *ids) { return builtIn().replace("\"openOn\": [\"mood\"]", ids); };
        QCOMPARE(mistakesIn(opensOn("\"openOn\": [\"steps\", \"mood\"]")), QStringList());
        const Project steps = with(project, opensOn("\"openOn\": [\"steps\", \"mood\"]"));
        QCOMPARE(steps.mainMeasure()->id, std::string("Steps"));
        QCOMPARE(with(steps, builtIn()).mainMeasure()->id, std::string("Mood"));
        // Medications have no chart of their own, and what isn't there can't be opened.
        QCOMPARE(with(project, opensOn("\"openOn\": [\"medications\", \"sleep\"]")).mainSet, std::string("Sleep"));
        Project mine = project;
        mine.mainSet = "Sleep";
        QCOMPARE(with(mine, nights()).mainSet, std::string("Sleep")); // it says nothing new about that
        mine.dataSets.pop_back();
        QCOMPARE(with(mine, opensOn("\"openOn\": [\"steps\"]")).mainSet, std::string("Sleep"));

        // It is one of the choices that can be written down.
        const auto file = Json::read(withChoices(builtIn().toStdString(), mine));
        QVERIFY(file.has_value());
        QCOMPARE(mistakesIn(QByteArray::fromStdString(file->write())), QStringList());
        QCOMPARE((*file)["chart"]["openOn"].write(), std::string("[\"sleep\",\"mood\"]"));
        QCOMPARE(withRecipe(project, *file).mainSet, std::string("Sleep"));
    }

    // Check for new data asks if this project's recipe says so, or that of one with the same data.
    void checkAsks()
    {
        QTemporaryDir place;
        AppModel app(place.path());
        HealthRecords records;
        records.today = Day(20003);
        records.steps = {{Day(20001), 5000}, {Day(20002), 6000}};
        const auto look = [&](bool isCheck) {
            auto made = std::make_unique<MadeUp>();
            MadeUp *health = made.get();
            app.setHealth(std::move(made));
            if (isCheck)
                app.checkHealth();
            else
                app.importHealth(false, false, true);
            emit health->finished(records, {});
        };
        app.createProject(QStringLiteral("Mine"));
        look(false);
        QVERIFY(app.finishTidy());
        app.finishChoosing();
        records.steps[0].count = 5500;
        look(true);
        QCOMPARE(app.check()->questions().size(), 0);
        QVERIFY(!app.check()->nothingNew());
        QVERIFY(app.useRecipe(builtIn().replace("use the new figure", "ask")).isEmpty());
        look(true);
        QCOMPARE(app.check()->questions().size(), 1);

        Project one;
        one.id = "one";
        one.dataSets.resize(1);
        one.dataSets[0].id = "steps";
        one.dataSets[0].source = "Apple Health";
        Project other = withRecipe(one, *Json::read(builtIn().replace("use the new figure", "ask").toStdString()));
        other.id = "other";
        QVERIFY(!rulesForCheck(one, {one}).steps->askWhenChanged);
        QVERIFY(rulesForCheck(one, {one, other}).steps->askWhenChanged);
        other.dataSets[0].id = "other steps";
        QVERIFY(!rulesForCheck(one, {one, other}).steps->askWhenChanged);
    }

    // Every rule has words of its own on the screen.
    void wordsForEachRule()
    {
        for (const Json &item : healthRecipeFile()["items"].items()) {
            Json other = Json::object();
            Json items = Json::list();
            Json empty = Json::object();
            Json read = Json::object();
            read.set("read", item["bringIn"]["read"]);
            empty.set("bringIn", read);
            items.add(empty);
            other.set("items", items);
            for (const RecipeChange &change : changesIn(other, healthRecipeFile())) {
                const QString text = changeText(change);
                const QString setting = toQt(change.setting);
                // These have only one value, or are in every recipe.
                if (setting == QStringLiteral("needs.iOS") || setting.startsWith(QStringLiteral("source."))
                    || setting == QStringLiteral("bringIn.keep")
                    || setting == QStringLiteral("show.detail") || setting.startsWith(QStringLiteral("show.scale"))
                    || setting == QStringLiteral("workOut.oneItemFor") || setting == QStringLiteral("workOut.amount")
                    || setting == QStringLiteral("workOut.doseCounts"))
                    continue;
                QVERIFY2(!setting.contains(u'.') || !text.contains(setting), qPrintable(text));
            }
        }
    }
};

QTEST_MAIN(TestRecipes)
#include "test_recipes.moc"
