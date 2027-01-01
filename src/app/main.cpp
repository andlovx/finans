// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/levels.h"
#include "gamecontroller.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtQuick3D/qquick3d.h>
#include <QRandomGenerator>
#include <QSurfaceFormat>
#include <QTimer>

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    // Qt Multimedia's PipeWire backend (the default since Qt 6.10 where a
    // PipeWire server runs) can hang the game while the sounds play: the
    // terminal fills with "QSocketNotifier: Invalid socket ... disabling".
    // PulseAudio's, which PipeWire also serves, plays them without; an
    // explicit QT_AUDIO_BACKEND still wins.
    if (!qEnvironmentVariableIsSet("QT_AUDIO_BACKEND"))
        qputenv("QT_AUDIO_BACKEND", "pulseaudio");
#endif
    QGuiApplication app(argc, argv);
    // The window's icon, and the menu entry it belongs to (Linux).
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/finans/icon/finans.png")));
    QGuiApplication::setDesktopFileName(QStringLiteral("se.finans.game"));
    // The OpenGL version and depth buffer the 3D pieces need (where OpenGL is
    // used), and multisampling for anti-aliased board shapes. Not on Android:
    // there a dialog over the game with a clipped list in it (the bank's
    // pages, a menu) was left mostly undrawn, and the screens are sharp
    // enough without. Asks the driver, so only once the application exists;
    // before any window.
#ifdef Q_OS_ANDROID
    const int samples = 0;
#else
    const int samples = 4;
#endif
    QSurfaceFormat::setDefaultFormat(QQuick3D::idealSurfaceFormat(samples));
    QGuiApplication::setApplicationName(QStringLiteral("Finans"));
    QGuiApplication::setOrganizationName(QStringLiteral("Finans"));
    QGuiApplication::setApplicationVersion(QStringLiteral(FINANS_VERSION));
    // The condensed print of the board (see resources/fonts/OFL.txt).
    for (const char *font : {"IBMPlexSansCondensed-Bold.ttf", "IBMPlexSansCondensed-SemiBold.ttf"}) {
        if (QFontDatabase::addApplicationFont(QStringLiteral(":/finans/fonts/") + QLatin1StringView(font)) < 0)
            qWarning("Could not load font %s", font);
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption demoOpt(QStringLiteral("demo"),
                               QStringLiteral("Start a local game with <n> computer players of random levels (development aid)."),
                               QStringLiteral("n"));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"),
                               QStringLiteral("Save a screenshot to <file> and quit (development aid)."),
                               QStringLiteral("file"));
    QCommandLineOption delayOpt(QStringLiteral("screenshot-delay"),
                                QStringLiteral("Milliseconds to wait before the screenshot."),
                                QStringLiteral("ms"), QStringLiteral("3000"));
    QCommandLineOption logOpt(QStringLiteral("log-file"),
                              QStringLiteral("Append a JSON Lines log of games hosted by this app to <file>."),
                              QStringLiteral("file"));
    QCommandLineOption fullScreenOpt(QStringLiteral("fullscreen"), QStringLiteral("Start in full screen mode (F11 toggles)."));
    QCommandLineOption renderOpt(QStringLiteral("render-markers"),
                                 QStringLiteral("Save pictures of the 3D pieces as PNG files in <dir> and quit (development aid)."),
                                 QStringLiteral("dir"));
    QCommandLineOption stepOpt(QStringLiteral("step"),
                               QStringLiteral("Let computer players in games hosted here wait for Next (N) before each action, "
                                              "to follow a game step by step (development aid)."));
    parser.addOptions({demoOpt, shotOpt, delayOpt, logOpt, fullScreenOpt, renderOpt, stepOpt});
    parser.process(app);

    // Fusion looks the same on Linux, Windows and macOS.
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);
    if (parser.isSet(renderOpt)) {
        const QDir dir(parser.value(renderOpt));
        engine.setInitialProperties({{QStringLiteral("outputDir"), dir.path()}});
        engine.loadFromModule("Finans", "MarkerStudio");
        if (engine.rootObjects().isEmpty())
            return EXIT_FAILURE;
        // A folder for each piece's pictures, made before the studio saves
        // the first one.
        const auto *controller = engine.singletonInstance<GameController *>("Finans", "GameController");
        QStringList folders{QStringLiteral("buildings")};
        for (const QVariant &m : controller->markers())
            folders.append(m.toMap().value(QStringLiteral("id")).toString());
        for (const QString &folder : folders) {
            if (!dir.mkpath(folder)) {
                qWarning("Could not make a folder in %s", qPrintable(dir.path()));
                return EXIT_FAILURE;
            }
        }
        return QGuiApplication::exec();
    }
    engine.loadFromModule("Finans", "Main");
    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;
    // The menu window has a see-through background, and none of the 3D or
    // multisampling of the format above: with it, some drivers show nothing
    // of the window. Set before the window is first shown.
    if (auto *menu = engine.rootObjects().constFirst()->findChild<QQuickWindow *>(QStringLiteral("menuWindow"))) {
        QSurfaceFormat format = QSurfaceFormat::defaultFormat();
        format.setSamples(0);
        format.setAlphaBufferSize(8);
        menu->setFormat(format);
    }
    auto *controller = engine.singletonInstance<GameController *>("Finans", "GameController");
    controller->attachEngine(&engine);
    controller->setLogFile(parser.value(logOpt));
    controller->setStepping(parser.isSet(stepOpt));
    // Screenshot runs take the language from the system (LC_ALL), not from last time.
    if (!parser.isSet(shotOpt))
        controller->rememberLanguage();
    if (parser.isSet(fullScreenOpt)
        && !QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "setFullScreen", Q_ARG(QVariant, true)))
        qWarning("Could not switch to full screen");

    if (parser.isSet(demoOpt)) {
        const QStringList markers{QStringLiteral("car_blue"), QStringLiteral("train_red"), QStringLiteral("boat_teal"),
                                  QStringLiteral("plane_orange"), QStringLiteral("car_yellow"), QStringLiteral("train_clear")};
        const int n = qBound(2, parser.value(demoOpt).toInt(), 6);
        // Each computer player gets a random level, from those available.
        const QStringList levels = finans::ai::levelIds();
        QVariantList seats;
        for (int i = 0; i < n; ++i) {
            seats.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("AI %1").arg(i + 1)},
                                     {QStringLiteral("marker"), markers.at(i)},
                                     {QStringLiteral("ai"), true},
                                     {QStringLiteral("level"), levels.at(QRandomGenerator::global()->bounded(static_cast<int>(levels.size())))}});
        }
        controller->startLocalGame(seats, false, 0);
    }

    if (parser.isSet(shotOpt)) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        const QString file = parser.value(shotOpt);
        QTimer::singleShot(parser.value(delayOpt).toInt(), &app, [window, file] {
            // At the menu the game window is hidden: take the menu window.
            QQuickWindow *shown = window;
            if (!window->isVisible())
                if (auto *menu = window->findChild<QQuickWindow *>(QStringLiteral("menuWindow")))
                    shown = menu;
            shown->grabWindow().save(file);
            // exit(), not quit(): quit() asks the window to close, and during a
            // game the window asks the player first.
            QCoreApplication::exit(0);
        });
    }
    return QGuiApplication::exec();
}
