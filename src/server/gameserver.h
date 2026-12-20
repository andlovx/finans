// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aidirector.h"
#include "ai/levels.h"
#include "core/engine.h"
#include "core/rules.h"
#include "net/connection.h"
#include "net/discovery.h"

#include <QHash>
#include <QFile>
#include <QHostAddress>
#include <QObject>
#include <QTcpServer>

#include <memory>

namespace finans::server {

// Hosts a single game table. Used both by the headless finans-server and
// in-process by the client for local (hot-seat / AI) games.
class GameServer : public QObject
{
    Q_OBJECT

public:
    explicit GameServer(QObject *parent = nullptr);
    ~GameServer() override;

    void setServerName(const QString &name) { m_name = name; }
    void setRules(const Rules &rules) { m_rules = rules; }
    void setSeed(quint32 seed) { m_seed = seed; }
    void setAiThinkDelay(int ms, int perStepMs = 250)
    {
        m_aiDelayMs = ms;
        m_aiStepMs = perStepMs;
    }

    // Computer players wait for stepAi() before each command (aiStepReady).
    void setAiStepping(bool on) { m_aiStepping = on; }
    void stepAi();

    // Appends a JSON Lines record of everything that happens at this table
    // (server messages, game start with seed and rules, every game event) to
    // path. An empty path turns the log off.
    bool setLogFile(const QString &path, QString *error = nullptr);

    bool listen(const QHostAddress &address, quint16 port, QString *error = nullptr);
    quint16 port() const { return m_tcp.serverPort(); }
    bool enableDiscovery(quint16 port);

    // A saved game: the engine's save and the seats, with the computer
    // players' levels. Empty while no game is going on.
    QJsonObject saveGame() const;
    // Sets the table of a saved game, before anyone has joined. Its players
    // take their seats again by joining under their own names (the marker
    // is the one they had); the computer players are seated already. When
    // the host starts it, the game goes on where it was saved; a seat
    // still empty then is played by the computer.
    bool loadGame(const QJsonObject &save, QString *error = nullptr);
    bool resuming() const { return m_resume != nullptr; }

    // The save file, the same for the app and finans-server: {format,
    // version, name, saved (ISO date), turn, players: the seats, game: the
    // saveGame()}. Empty while no game is going on. An empty name is the
    // players' names.
    static constexpr int SaveFileVersion = 1;
    static bool isSaveFile(const QJsonObject &doc);
    QJsonObject saveFile(const QString &name = {}) const;
    bool loadFile(const QJsonObject &doc, QString *error = nullptr);
    static bool writeFile(const QString &path, const QJsonObject &doc, QString *error = nullptr);
    // Saves the game to path whenever a new turn begins, from the start (or
    // the resumption) to the end of the game. An empty path turns it off.
    void setAutosave(const QString &path) { m_autosave = path; }

    bool gameStarted() const { return m_engine != nullptr; }
    const GameEngine *engine() const { return m_engine.get(); }
    QJsonObject info() const;

signals:
    void logMessage(const QString &message);
    // A computer player's command, decided and waiting for stepAi().
    void aiStepReady(const QJsonObject &command);

private:
    struct ClientInfo {
        int id = 0;
        net::Connection *connection = nullptr;
        QString name;
        bool welcomed = false;
        bool host = false;
    };
    struct Seat {
        QString name;
        QString marker;
        bool ai = false;
        int clientId = -1;
        ai::Level level = ai::DefaultLevel; // computer players only
    };

    void onNewConnection();
    void onMessage(int clientId, const QJsonObject &msg);
    void onDisconnected(int clientId);

    void handleHello(ClientInfo &c, const QJsonObject &msg);
    void handleJoin(ClientInfo &c, const QJsonObject &msg, bool ai);
    void takeSavedSeat(ClientInfo &c, const QString &name, bool ai);
    void handleStart(ClientInfo &c);
    void handleCommand(ClientInfo &c, const QJsonObject &msg);
    void handleChat(ClientInfo &c, const QJsonObject &msg);
    void handleSave(ClientInfo &c, const QJsonObject &msg);

    QString validateSeat(const QString &name, const QString &marker) const;
    void sendError(ClientInfo &c, const QString &message);
    void broadcast(const QJsonObject &msg);
    void broadcastLobby();
    void broadcastState();
    QJsonObject lobbyMessage() const;
    void writeLog(const QString &kind, QJsonObject record);
    void autosave();

    QTcpServer m_tcp;
    QHash<int, ClientInfo> m_clients;
    int m_nextClientId = 1;
    int m_nextChatId = 1;
    QList<Seat> m_seats;
    Rules m_rules;
    quint32 m_seed;
    QString m_name;
    int m_aiDelayMs = 700;
    bool m_aiStepping = false;
    int m_aiStepMs = 250;
    std::unique_ptr<GameEngine> m_engine;
    std::unique_ptr<GameEngine> m_resume; // a saved game, until it is started
    QString m_autosave;
    int m_autosavedTurn = -1;
    std::unique_ptr<ai::AiDirector> m_ai;
    std::unique_ptr<net::DiscoveryResponder> m_discovery;
    QFile m_logFile;
};

} // namespace finans::server
