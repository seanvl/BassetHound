// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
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
    parser.addOptions({screenshot, size, theme});
    parser.process(app);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("theme"), parser.value(theme)}});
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
