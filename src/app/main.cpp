// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"
#include "healthfile.h"
#include "keyboard.h"
#include "trackpad.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

// The last one, because a dialog comes after the page that it is over.
static QQuickItem *findButton(QQuickItem *parent, const QString &text)
{
    const QList<QQuickItem *> children = parent->childItems();
    for (auto child = children.rbegin(); child != children.rend(); ++child) {
        if (!(*child)->isVisible())
            continue;
        if (QQuickItem *found = findButton(*child, text))
            return found;
        if ((*child)->property("text").toString().startsWith(text) && (*child)->metaObject()->indexOfSignal("clicked()") >= 0)
            return *child;
    }
    return nullptr;
}

// The box to type in with this label, also if it has to be scrolled to.
static QQuickItem *findField(QQuickItem *parent, const QString &label)
{
    const QList<QQuickItem *> children = parent->childItems();
    for (auto child = children.rbegin(); child != children.rend(); ++child) {
        if (!(*child)->isVisible())
            continue;
        if (QQuickItem *found = findField(*child, label))
            return found;
        if ((*child)->property("cursorRectangle").isValid() && ((*child)->property("placeholderText").toString().startsWith(label)
                || (*child)->parentItem()->property("label").toString().startsWith(label)))
            return *child;
    }
    return nullptr;
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Basset Hound"));
    QCoreApplication::setApplicationVersion(QStringLiteral(BASSETHOUND_VERSION));

    // Options for checking the app without a person at the screen.
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption screenshot(QStringLiteral("screenshot"),
        QStringLiteral("Save a picture of the window to <file>, then quit."), QStringLiteral("file"));
    const QCommandLineOption size(QStringLiteral("size"),
        QStringLiteral("Window size, such as 390x844."), QStringLiteral("size"));
    const QCommandLineOption theme(QStringLiteral("theme"),
        QStringLiteral("Use light or dark instead of the system setting."), QStringLiteral("theme"));
    const QCommandLineOption folder(QStringLiteral("data"),
        QStringLiteral("Keep projects in <folder> instead of the usual place."), QStringLiteral("folder"));
    const QCommandLineOption sample(QStringLiteral("sample"),
        QStringLiteral("Open the made-up example."));
    const QCommandLineOption layers(QStringLiteral("layers"),
        QStringLiteral("With --sample, add layers to the chart, such as daylight,temperature. Weather is "
                       "looked up from NASA."), QStringLiteral("names"));
    const QCommandLineOption weather(QStringLiteral("weather"),
        QStringLiteral("Read NASA's answer from <file> instead of the internet."), QStringLiteral("file"));
    const QCommandLineOption dots(QStringLiteral("dots"),
        QStringLiteral("Show a dot for each day behind the line of the chart."));
    const QCommandLineOption import(QStringLiteral("import"),
        QStringLiteral("Start a project from <file>."), QStringLiteral("file"));
    const QCommandLineOption ask(QStringLiteral("ask"),
        QStringLiteral("With --import or --bring-in, show the questions. The answers, with commas between them, go on "
                       "to the next one: a key such as levels, or usual."), QStringLiteral("answers"));
    const QCommandLineOption accept(QStringLiteral("accept"),
        QStringLiteral("With --import, accept what the app guessed and ticked, and show the chart."));
    const QCommandLineOption goal(QStringLiteral("goal"),
        QStringLiteral("With --import, say what to find out: the number of the choice, from 1."), QStringLiteral("number"));
    const QCommandLineOption doses(QStringLiteral("doses"),
        QStringLiteral("Show each medication on the chart together or by dose."), QStringLiteral("way"));
    const QCommandLineOption then(QStringLiteral("then"),
        QStringLiteral("With --import and --accept, import another file into the same project."),
        QStringLiteral("file"));
    const QCommandLineOption until(QStringLiteral("until"),
        QStringLiteral("With --import or --then, carry on to <screen>: choose or chart."), QStringLiteral("screen"));
    const QCommandLineOption showList(QStringLiteral("list"),
        QStringLiteral("Open the list of what can go on the chart."));
    const QCommandLineOption compact(QStringLiteral("compact"),
        QStringLiteral("Squeeze the levels of mood that no day on the chart has."));
    const QCommandLineOption unfold(QStringLiteral("unfold"),
        QStringLiteral("Open every part of the answer on the chart: all, or also help or answers."), QStringLiteral("what"));
    const QCommandLineOption pick(QStringLiteral("pick"),
        QStringLiteral("Tap this group of alike days, from 1."), QStringLiteral("number"));
    const QCommandLineOption days(QStringLiteral("days"),
        QStringLiteral("Show this many days. 0 shows all."), QStringLiteral("number"));
    const QCommandLineOption edit(QStringLiteral("edit"),
        QStringLiteral("With --sample, show how the data is read."));
    const QCommandLineOption thing(QStringLiteral("thing"),
        QStringLiteral("With --edit, pick the one with this name."), QStringLiteral("name"));
    const QCommandLineOption turn(QStringLiteral("turn"),
        QStringLiteral("With --edit or --my-data, open or close these groups, such as archived,archived/A to C."), QStringLiteral("groups"));
    const QCommandLineOption several(QStringLiteral("several"),
        QStringLiteral("With --edit, tick several: the groups with these names, such as current,measures."), QStringLiteral("groups"));
    const QCommandLineOption yesNo(QStringLiteral("yes-no"),
        QStringLiteral("Show everything as yes or no: alike, dates, or main or the name of a layer to "
                       "change what counts as yes for it."), QStringLiteral("way"));
    const QCommandLineOption overTime(QStringLiteral("over-time"),
        QStringLiteral("Show the chart over time, whatever the project opens on."));
    const QCommandLineOption groups(QStringLiteral("groups"),
        QStringLiteral("Show moods in the user's own groups: chart, or edit for changing them."), QStringLiteral("way"));
    const QCommandLineOption newProject(QStringLiteral("new"),
        QStringLiteral("Start an empty project."));
    const QCommandLineOption logs(QStringLiteral("log"),
        QStringLiteral("Log something, such as Mood=yes,Coffee=no, and show the screen for that. Something new is "
                       "a yes or no, or a number if that is what it says."), QStringLiteral("entries"));
    const QCommandLineOption logInto(QStringLiteral("log-into"),
        QStringLiteral("Show the screen for logging <thing>, or new, span, or tap for the one-tap items. "
                       "Trip,2025-12-01,2025-12-08 logs a span."), QStringLiteral("thing"));
    const QCommandLineOption press(QStringLiteral("press"),
        QStringLiteral("Press the button whose text starts like this, and then the next one with | between them."), QStringLiteral("buttons"));
    const QCommandLineOption type(QStringLiteral("type"),
        QStringLiteral("Start typing in the box whose label starts like this, after --press."), QStringLiteral("label"));
    const QCommandLineOption keyboard(QStringLiteral("keyboard"),
        QStringLiteral("Draw a gray keyboard at <place>, such as 0,508,390,336, and make room for it as on a phone. "
                       "With +close it goes away again."), QStringLiteral("place"));
    const QCommandLineOption entries(QStringLiteral("entries"),
        QStringLiteral("Show the entries of the main measure."));
    const QCommandLineOption health(QStringLiteral("health"),
        QStringLiteral("Use the made-up records in <file> as this device's Apple Health."), QStringLiteral("file"));
    const QCommandLineOption saveHealth(QStringLiteral("save-health"),
        QStringLiteral("With --health, let the app save moods in that file too: on, or off until you turn it on."),
        QStringLiteral("state"));
    const QCommandLineOption check(QStringLiteral("check"),
        QStringLiteral("Look for new records in Apple Health."));
    const QCommandLineOption recipe(QStringLiteral("recipe"),
        QStringLiteral("With --open, let the project read its data by the recipe in <file>."), QStringLiteral("file"));
    const QCommandLineOption recipes(QStringLiteral("recipes"),
        QStringLiteral("With --open, show the recipes, or look at the one with this <name>, or use it after =, or change it after ~."),
        QStringLiteral("name"));
    const QCommandLineOption recipesFolder(QStringLiteral("recipes-folder"),
        QStringLiteral("Use <folder> for the recipes instead of the usual place."), QStringLiteral("folder"));
    const QCommandLineOption importPage(QStringLiteral("import-page"),
        QStringLiteral("Show the screen for importing."));
    const QCommandLineOption bringIn(QStringLiteral("bring-in"),
        QStringLiteral("With --health, start a project with all of its records."));
    const QCommandLineOption open(QStringLiteral("open"),
        QStringLiteral("Open the project with this <id>."), QStringLiteral("id"));
    const QCommandLineOption myData(QStringLiteral("my-data"),
        QStringLiteral("Show everything in My data."));
    const QCommandLineOption deleteData(QStringLiteral("delete"),
        QStringLiteral("Ask whether to delete the data with this <name>."), QStringLiteral("name"));
    const QCommandLineOption memory(QStringLiteral("memory"),
        QStringLiteral("Add things from memory, such as \"I slept well,2025-12-01,2025-12-20\", with | between them. "
                       "After the dates can come \"open\" if it is still going, and then what it is about."),
        QStringLiteral("things"));
    const QCommandLineOption memoryStep(QStringLiteral("memory-step"),
        QStringLiteral("With --memory, show the first one: one, question, count, or form for adding another."),
        QStringLiteral("step"));
    const QCommandLineOption search(QStringLiteral("search"),
        QStringLiteral("Show only the projects that match <words>."), QStringLiteral("words"));
    parser.addOptions({compact, unfold, pick, days, ask, bringIn, memory, memoryStep, myData, deleteData, search, open, importPage, health, saveHealth, check, recipe, recipes, recipesFolder, screenshot, size, theme, folder, sample, layers, weather,
                       import, accept, goal, doses, then, until, dots, showList, edit, thing, turn, several, yesNo, overTime, groups, newProject, logs, logInto,
                       press, type, keyboard, entries});
    parser.process(app);

    QString recipesPath = parser.value(recipesFolder);
#ifdef Q_OS_IOS
    // The only folder of an app that Files shows. My data is somewhere else.
    if (recipesPath.isEmpty())
        recipesPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/Recipes");
#endif
    AppModel model(parser.isSet(folder)
        ? parser.value(folder) : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), recipesPath);
    if (parser.isSet(weather))
        model.setWeatherAddress(QUrl::fromLocalFile(QFileInfo(parser.value(weather)).absoluteFilePath()));
    if (parser.isSet(health))
        model.setHealth(healthFromFile(parser.value(health)));
    // Pictures of the other screens of an import go to those right away.
    model.setGuided(!parser.isSet(import) || (parser.isSet(ask) && !parser.isSet(then)));
    const auto answer = [&] {
        for (const QString &key : parser.value(ask).split(u',', Qt::SkipEmptyParts)) {
            if (key.startsWith(u'=')) { // stays on the question
                model.wizard()->choose(key.mid(1));
                return;
            }
            if (key != QStringLiteral("usual"))
                model.wizard()->choose(key);
            model.nextQuestion();
        }
    };
    if (parser.isSet(saveHealth)) {
        model.healthSaver()->setWriter(healthToFile(parser.value(health)));
        model.healthSaver()->setOn(parser.value(saveHealth) == QStringLiteral("on"));
    }
    if (parser.isSet(bringIn)) {
        model.createProject(QStringLiteral("My days"));
        model.importHealth(true, true, true, true);
        answer();
        if (parser.value(until) == QStringLiteral("chart"))
            model.finishChoosing();
    }
    if (parser.isSet(open))
        model.openProject(parser.value(open));
    if (parser.isSet(recipe)) {
        QFile file(parser.value(recipe));
        if (!file.open(QIODevice::ReadOnly)) {
            qCritical("%s", qPrintable(file.errorString()));
            return 1;
        }
        const QStringList mistakes = model.useRecipe(file.readAll());
        for (const QString &mistake : mistakes)
            qCritical("%s", qPrintable(mistake));
        if (!mistakes.isEmpty())
            return 1;
    }
    if (parser.isSet(sample))
        model.openSample();
    if (parser.isSet(layers)) {
        model.allowWeather();
        for (const QString &layer : parser.value(layers).split(u','))
            model.addLayer(layer);
    }
    if (parser.isSet(import)) {
        const QFileInfo file(parser.value(import));
        const QString problem = model.createProject(file.completeBaseName());
        if (!problem.isEmpty()) {
            qCritical("%s", qPrintable(problem));
            return 1;
        }
        model.importFile(QUrl::fromLocalFile(file.absoluteFilePath()));
        if (!parser.isSet(then))
            answer();
        if (parser.isSet(goal))
            model.tidy()->setGoal(model.tidy()->goals().value(parser.value(goal).toInt() - 1).toMap()[QStringLiteral("key")].toString());
        if (parser.isSet(accept)) {
            model.finishTidy();
            model.finishChoosing();
        }
        if (parser.isSet(then)) {
            model.setGuided(parser.isSet(ask));
            model.importFile(QUrl::fromLocalFile(QFileInfo(parser.value(then)).absoluteFilePath()));
            answer();
        }
        if (parser.isSet(until) && model.tidy()->isImporting())
            model.finishTidy();
        if (parser.value(until) == QStringLiteral("chart"))
            model.finishChoosing();
    }
    if (parser.isSet(doses)) {
        for (const QVariant &layer : model.layers())
            model.setByDose(layer.toMap()[QStringLiteral("key")].toString(), parser.value(doses) != QStringLiteral("together"));
    }
    if (parser.isSet(dots))
        model.setShowDots(true);
    if (parser.isSet(compact))
        model.chartSettings()->setCompact(true);
    if (parser.isSet(days))
        model.memory()->setDays(parser.value(days).toInt());
    if (parser.isSet(search)) {
        model.list()->setSearch(parser.value(search));
        model.chartList()->setSearch(parser.value(search));
    }
    if (parser.isSet(check))
        model.checkHealth();
    if (parser.isSet(importPage))
        model.showImport();
    if (parser.isSet(edit)) {
        model.editData();
        for (const QVariant &item : model.myData()->items()) {
            if (parser.isSet(thing) && item.toMap()[QStringLiteral("name")] == parser.value(thing))
                model.dataList()->pick(item.toMap()[QStringLiteral("key")].toString());
        }
        for (const QString &group : parser.value(turn).split(u',', Qt::SkipEmptyParts))
            model.dataList()->toggle(group);
        model.dataList()->setSearch(parser.value(search));
        model.dataList()->setSelecting(parser.isSet(several));
        for (const QString &group : parser.value(several).split(u',', Qt::SkipEmptyParts))
            model.dataList()->tickAll(group);
    }
    if (parser.isSet(newProject))
        model.createProject(QStringLiteral("My days"));
    if (parser.isSet(myData)) {
        model.showMyData();
        for (const QVariant &item : model.myData()->items()) {
            if (parser.isSet(thing) && item.toMap()[QStringLiteral("name")] == parser.value(thing))
                model.myDataList()->pick(item.toMap()[QStringLiteral("key")].toString());
        }
        for (const QString &group : parser.value(turn).split(u',', Qt::SkipEmptyParts))
            model.myDataList()->toggle(group);
        model.myDataList()->setSearch(parser.value(search));
    }
    for (const QVariant &item : model.myData()->items()) {
        if (parser.isSet(deleteData) && item.toMap()[QStringLiteral("name")] == parser.value(deleteData))
            model.askToDelete(item.toMap()[QStringLiteral("key")].toString());
    }
    if (parser.isSet(logs)) {
        model.showLog();
        for (const QString &entry : parser.value(logs).split(u',', Qt::SkipEmptyParts)) {
            const QString name = entry.section(u'=', 0, 0);
            const QString value = entry.section(u'=', 1);
            QString key;
            for (const QVariant &thing : model.log()->things()) {
                if (thing.toMap()[QStringLiteral("name")] == name)
                    key = thing.toMap()[QStringLiteral("key")].toString();
            }
            bool isNumber = false;
            value.toDouble(&isNumber);
            const QString way = isNumber ? QStringLiteral("number") : QStringLiteral("yesno");
            const bool done = key.isEmpty() ? model.log()->create(name, way, {}, value, LogModel::addsUp(name, {}))
                                            : model.log()->log(key, value);
            if (!done && model.log()->conflict().isEmpty()) { // a question on the screen is fine
                qCritical("Could not log %s", qPrintable(entry));
                return 1;
            }
        }
    }
    if (parser.isSet(logInto)) {
        model.showLog();
        QString showing = parser.value(logInto);
        if (const QStringList span = showing.split(u','); span.size() == 3) { // name, first and last day
            model.log()->logSpan({}, span[0], span[1], span[2]);
            showing.clear();
        }
        for (const QVariant &thing : model.log()->things()) {
            if (thing.toMap()[QStringLiteral("name")] == showing)
                showing = thing.toMap()[QStringLiteral("key")].toString();
        }
        model.log()->setShowing(showing);
    }
    if (parser.isSet(entries) && model.mainMeasure())
        model.showEntries(QString::fromStdString(model.mainMeasure()->id));
    if (parser.isSet(overTime)) {
        model.showChart();
        model.setAsYesNo(false);
    }
    if (parser.isSet(yesNo)) {
        model.showChart();
        model.setAsYesNo(true);
        const QString way = parser.value(yesNo);
        model.yesNo()->setGrouped(way != QStringLiteral("dates"));
        if (way == QStringLiteral("main") && model.mainMeasure())
            model.yesNo()->setEditing(QStringLiteral("data:") + QString::fromStdString(model.mainMeasure()->id));
        else if (way != QStringLiteral("dates") && way != QStringLiteral("alike"))
            model.yesNo()->setEditing(way);
    }

    if (parser.isSet(groups)) {
        model.showChart();
        model.groups()->start();
        if (parser.value(groups) == QStringLiteral("chart"))
            model.groups()->save();
    }

    for (const QString &thing : parser.value(memory).split(u'|', Qt::SkipEmptyParts)) {
        const QStringList parts = thing.split(u',');
        const bool isOpen = parts.value(3) == QStringLiteral("open");
        // What is still going lasts to the day when it is written down.
        if (isOpen)
            model.memory()->setClock([=] { return QDate::fromString(parts.value(2), Qt::ISODate); });
        model.memory()->add(model.page());
        model.memory()->enter(QStringLiteral("text"), parts.value(0));
        model.memory()->enter(QStringLiteral("first"), parts.value(1));
        model.memory()->enter(QStringLiteral("last"), parts.value(2));
        model.memory()->enter(QStringLiteral("stillGoing"), isOpen);
        for (const QVariant &choice : model.memory()->aboutChoices()) {
            if (parts.size() > 4 && choice.toMap()[QStringLiteral("name")] == parts[4])
                model.memory()->enter(QStringLiteral("about"), choice.toMap()[QStringLiteral("key")]);
        }
        const bool isSaved = model.memory()->save();
        model.memory()->setClock(&QDate::currentDate);
        if (!isSaved) {
            qCritical("Could not add %s", qPrintable(thing));
            return 1;
        }
    }
    if (const QString step = parser.value(memoryStep); step == QStringLiteral("form")) {
        model.memory()->add(QStringLiteral("chart"));
    } else if (!step.isEmpty()) {
        model.memory()->show(model.memory()->items().value(0).toMap()[QStringLiteral("key")].toString(),
                             QStringLiteral("chart"));
        if (step != QStringLiteral("one"))
            model.memory()->ask();
        if (step == QStringLiteral("count"))
            model.memory()->count();
    }

    if (parser.isSet(recipes)) {
        model.showRecipes();
        for (const QVariant &file : model.recipes()->files()) {
            if (file.toMap()[QStringLiteral("name")] == QString(parser.value(recipes)).remove(u'=').remove(u'~')) {
                const QString key = file.toMap()[QStringLiteral("key")].toString();
                if (parser.value(recipes).startsWith(u'~'))
                    model.recipes()->edit(key);
                else
                    model.recipes()->choose(key);
            }
        }
        if (parser.value(recipes).startsWith(u'='))
            model.recipes()->use();
    }

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("theme"), parser.value(theme)},
                                 {QStringLiteral("showList"), parser.isSet(showList)},
                                 {QStringLiteral("unfold"), parser.value(unfold)},
                                 {QStringLiteral("showGuide"), parser.value(recipes) == QStringLiteral("guide")},
                                 {QStringLiteral("showGroups"), parser.value(groups) == QStringLiteral("edit")}});
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/BassetHound/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 1;
#ifdef Q_OS_IOS
    new Trackpad(window); // belongs to the window
#endif

    if (parser.isSet(size)) {
        const QStringList parts = parser.value(size).split(QLatin1Char('x'));
        const QSize wanted(parts.value(0).toInt(), parts.value(1).toInt());
        if (parts.size() != 2 || wanted.isEmpty()) {
            qCritical("--size must look like 390x844");
            return 1;
        }
        window->resize(wanted);
    }

    if (parser.isSet(pick))
        QTimer::singleShot(300, window, [&] { model.yesNo()->pickMix(parser.value(pick).toInt() - 1); }); // once all is read

    const QStringList pressed = parser.value(press).split(u'|', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i < pressed.size(); ++i) {
        QTimer::singleShot(200 * int(i + 1), window, [window, text = pressed[i]] {
            QQuickItem *button = findButton(window->contentItem(), text);
            if (button && button->property("checkable").toBool()) {
                QMetaObject::invokeMethod(button, "toggle");
                QMetaObject::invokeMethod(button, "toggled");
            }
            if (!button || !QMetaObject::invokeMethod(button, "clicked"))
                qCritical("There is no button %s", qPrintable(text));
        });
    }

    int ready = 200 * int(pressed.size());
    QRectF typingAt;
    if (parser.isSet(type) || parser.isSet(keyboard)) {
        ready += 200;
        QTimer::singleShot(ready, window, [&, window] {
            if (parser.isSet(type)) {
                if (QQuickItem *field = findField(window->contentItem(), parser.value(type)))
                    field->forceActiveFocus();
                else
                    qCritical("There is no box %s", qPrintable(parser.value(type)));
            }
            const QStringList place = parser.value(keyboard).section(u'+', 0, 0).split(u',');
            auto *room = engine.singletonInstance<Keyboard *>(qmlTypeId("BassetHound", 1, 0, "Keyboard"));
            if (!room || place.size() != 4)
                return;
            typingAt = QRectF(place[0].toDouble(), place[1].toDouble(), place[2].toDouble(), place[3].toDouble());
            room->place(typingAt, window->size());
            if (parser.value(keyboard).endsWith(QStringLiteral("+close"))) {
                QTimer::singleShot(400, window, [&, window, room] {
                    typingAt = {};
                    room->place({}, window->size());
                });
            }
        });
        ready += 800;
    }

    if (parser.isSet(screenshot)) {
        QTimer::singleShot(500 + ready, window, [&] {
            QImage picture = window->grabWindow();
            if (!typingAt.isEmpty()) {
                const qreal scale = picture.width() / qreal(window->width());
                QPainter(&picture).fillRect(QRectF(typingAt.topLeft() * scale, typingAt.size() * scale), QColor(150, 150, 160));
            }
            const bool saved = picture.save(parser.value(screenshot));
            if (!saved)
                qCritical("Could not save the screenshot");
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }
    return QCoreApplication::exec();
}
