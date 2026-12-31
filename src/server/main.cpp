// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/protocol.h"
#include "server/gameserver.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>

#include <cstdio>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("finans-server"));
    QCoreApplication::setApplicationVersion(QStringLiteral(FINANS_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Headless game server for Finans (LAN play)."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption portOpt({QStringLiteral("p"), QStringLiteral("port")}, QStringLiteral("TCP port."),
                               QStringLiteral("port"), QString::number(finans::protocol::DefaultTcpPort));
    QCommandLineOption nameOpt({QStringLiteral("n"), QStringLiteral("name")}, QStringLiteral("Server name shown to clients."),
                               QStringLiteral("name"));
    QCommandLineOption seedOpt(QStringLiteral("seed"), QStringLiteral("Random seed (for reproducible games)."), QStringLiteral("seed"));
    QCommandLineOption diceOpt(QStringLiteral("dice"), QStringLiteral("Number of dice (1 or 2)."), QStringLiteral("count"));
    QCommandLineOption noDiscoveryOpt(QStringLiteral("no-discovery"), QStringLiteral("Do not answer LAN discovery probes."));
    QCommandLineOption logOpt(QStringLiteral("log-file"),
                              QStringLiteral("Append a JSON Lines log of the game to <file>."), QStringLiteral("file"));
    QCommandLineOption loadOpt(QStringLiteral("load"),
                               QStringLiteral("Open the table of the game saved in <file>. Its players join under the names "
                                              "they had; the host (a player on this computer, or else the first to connect) starts it."),
                               QStringLiteral("file"));
    QCommandLineOption saveOpt(QStringLiteral("save"),
                               QStringLiteral("Save the game to <file> whenever a new turn begins (it may be the --load file)."),
                               QStringLiteral("file"));
    parser.addOptions({portOpt, nameOpt, seedOpt, diceOpt, noDiscoveryOpt, logOpt, loadOpt, saveOpt});
    parser.process(app);

    finans::server::GameServer server;
    QObject::connect(&server, &finans::server::GameServer::logMessage, [](const QString &m) {
        std::fprintf(stdout, "%s\n", qPrintable(m));
        std::fflush(stdout);
    });
    if (parser.isSet(logOpt)) {
        QString logError;
        if (!server.setLogFile(parser.value(logOpt), &logError)) {
            std::fprintf(stderr, "Cannot open log file %s: %s\n", qPrintable(parser.value(logOpt)), qPrintable(logError));
            return 1;
        }
    }
    if (parser.isSet(nameOpt))
        server.setServerName(parser.value(nameOpt));
    if (parser.isSet(seedOpt))
        server.setSeed(parser.value(seedOpt).toUInt());
    if (parser.isSet(diceOpt)) {
        finans::Rules rules = finans::Rules::loadDefault();
        rules.diceCount = qBound(1, parser.value(diceOpt).toInt(), 2);
        server.setRules(rules);
    }

    if (parser.isSet(loadOpt)) {
        QFile file(parser.value(loadOpt));
        if (!file.open(QIODevice::ReadOnly)) {
            std::fprintf(stderr, "Cannot open %s: %s\n", qPrintable(file.fileName()), qPrintable(file.errorString()));
            return 1;
        }
        QString loadError;
        if (!server.loadFile(QJsonDocument::fromJson(file.readAll()).object(), &loadError)) {
            std::fprintf(stderr, "Cannot load %s: %s\n", qPrintable(file.fileName()), qPrintable(loadError));
            return 1;
        }
    }
    if (parser.isSet(saveOpt))
        server.setAutosave(parser.value(saveOpt));

    QString error;
    if (!server.listen(QHostAddress::Any, static_cast<quint16>(parser.value(portOpt).toUInt()), &error)) {
        std::fprintf(stderr, "Cannot listen: %s\n", qPrintable(error));
        return 1;
    }
    if (!parser.isSet(noDiscoveryOpt))
        server.enableDiscovery(finans::protocol::DiscoveryPort);
    return app.exec();
}
