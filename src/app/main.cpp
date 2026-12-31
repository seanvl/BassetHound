// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "appmodel.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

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
    const QCommandLineOption accept(QStringLiteral("accept"),
        QStringLiteral("With --import, accept what the app guessed and ticked, and show the chart."));
    const QCommandLineOption then(QStringLiteral("then"),
        QStringLiteral("With --import and --accept, import another file into the same project."),
        QStringLiteral("file"));
    const QCommandLineOption until(QStringLiteral("until"),
        QStringLiteral("With --import or --then, carry on to <screen>: choose or chart."), QStringLiteral("screen"));
    const QCommandLineOption showList(QStringLiteral("list"),
        QStringLiteral("Open the list of what can go on the chart."));
    const QCommandLineOption edit(QStringLiteral("edit"),
        QStringLiteral("With --sample, show how the data is read."));
    const QCommandLineOption search(QStringLiteral("search"),
        QStringLiteral("Show only the projects that match <words>."), QStringLiteral("words"));
    const QCommandLineOption health(QStringLiteral("health"),
        QStringLiteral("Start a project from the health app of this device. It asks for permission."));
    parser.addOptions({health, search, screenshot, size, theme, folder, sample, layers, weather,
                       import, accept, then, until, dots, showList, edit});
    parser.process(app);

    AppModel model(parser.isSet(folder)
        ? parser.value(folder) : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    if (parser.isSet(weather))
        model.setWeatherAddress(QUrl::fromLocalFile(QFileInfo(parser.value(weather)).absoluteFilePath()));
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
        if (parser.isSet(accept)) {
            model.finishTidy();
            model.finishChoosing();
        }
        if (parser.isSet(then))
            model.importFile(QUrl::fromLocalFile(QFileInfo(parser.value(then)).absoluteFilePath()));
        if (parser.isSet(until))
            model.finishTidy();
        if (parser.value(until) == QStringLiteral("chart"))
            model.finishChoosing();
    }
    if (parser.isSet(dots))
        model.setShowDots(true);
    if (parser.isSet(search))
        model.list()->setSearch(parser.value(search));
    if (parser.isSet(edit))
        model.editData();

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("theme"), parser.value(theme)},
                                 {QStringLiteral("showList"), parser.isSet(showList)}});
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/BassetHound/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 1;

    if (parser.isSet(size)) {
        const QStringList parts = parser.value(size).split(QLatin1Char('x'));
        const QSize wanted(parts.value(0).toInt(), parts.value(1).toInt());
        if (parts.size() != 2 || wanted.isEmpty()) {
            qCritical("--size must look like 390x844");
            return 1;
        }
        window->resize(wanted);
    }

    if (parser.isSet(health)) {
        model.createProject(QStringLiteral("My health"));
        // The question about permission needs a window to show over.
        QTimer::singleShot(1000, &model, [&model] { model.importHealth(true, true, true); });
    }

    if (parser.isSet(screenshot)) {
        QTimer::singleShot(500, window, [&] {
            const bool saved = window->grabWindow().save(parser.value(screenshot));
            if (!saved)
                qCritical("Could not save the screenshot");
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }
    return QCoreApplication::exec();
}
