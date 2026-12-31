// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aidirector.h"
#include "ai/levels.h"
#include "core/engine.h"
#include "core/rules.h"
#include "net/connection.h"
#include "net/discovery.h"
#include "net/framing.h"

#include <QHash>
#include <QFile>
#include <QJsonArray>
#include <QHostAddress>
#include <QObject>
#include <QTcpServer>

#include <functional>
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
    // A seed of its own makes the same dice and cards for the same moves
    // (finans-server --seed), and so turns fair play off: the dice then come
    // from the server alone. See core/fairplay.h.
    void setSeed(quint32 seed)
    {
        m_seed = seed;
        m_fairDice = false;
    }
    bool fairDice() const { return m_fairDice; }
    // The largest message the server sends with the audit of a game; above
    // it the steps go first, in auditSteps messages. A client takes no frame
    // larger than net::FrameDecoder::MaxFrameSize.
    void setMaxAuditMessage(qsizetype bytes) { m_maxAuditMessage = bytes; }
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
    // For tests, where every client is at this computer: which clients, by
    // id, count as being so (see handleHello); by default those connecting
    // from its own addresses.
    void setThisComputerCheck(std::function<bool(int clientId)> check) { m_thisComputer = std::move(check); }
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
    // players' names. Making one tells everyone at the table its
    // fingerprint().
    static constexpr int SaveFileVersion = 1;
    static bool isSaveFile(const QJsonObject &doc);
    QJsonObject saveFile(const QString &name = {}) const;
    bool loadFile(const QJsonObject &doc, QString *error = nullptr);
    static bool writeFile(const QString &path, const QJsonObject &doc, QString *error = nullptr);
    // Saves the game to path whenever a new turn begins, from the start (or
    // the resumption) to the end of the game. An empty path turns it off.
    void setAutosave(const QString &path) { m_autosave = path; }

    // Seat keys. A person who joins gets a key for their seat, which only
    // their computer keeps; the server and the save keep a hash of it. A
    // seat of a saved game, or one the computer took over when its player
    // left, is taken back only with its key. A server on this computer only
    // (a game on one machine) can do without them.
    void setSeatKeysRequired(bool on) { m_keysRequired = on; }
    // This table's game, the same after a save is loaded: where a player's
    // computer keeps its keys and the fingerprints of the saves it saw made.
    QString gameId() const { return m_gameId; }
    // What a save's game is, so that a change to it shows: the hex SHA-256
    // of the "game" part of a save file. Sent to everyone at the table when
    // a save is made, and in the lobby of a saved game.
    static QString fingerprint(const QJsonObject &game);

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
        QString commit;          // of its contribution to the dice, from join
        QByteArray contribution; // shown at the start
        bool busy = false;       // its screen still shows what happened
    };
    struct Seat {
        QString name;
        QString marker;
        bool ai = false;
        int clientId = -1;
        ai::Level level = ai::DefaultLevel; // computer players only
        QString keyHash;                    // people only; empty in a save from before keys
        bool abandoned = false;             // a person's seat the computer plays since they left
    };

    void onNewConnection();
    void onMessage(int clientId, const QJsonObject &msg);
    // Computer players wait while any screen is busy.
    void updateAiWaiting();
    void onDisconnected(int clientId);

    void handleHello(ClientInfo &c, const QJsonObject &msg);
    void handleJoin(ClientInfo &c, const QJsonObject &msg, bool ai);
    void takeSavedSeat(ClientInfo &c, const QString &name, const QString &key, bool ai);
    bool takeSeatBack(ClientInfo &c, const QString &name, const QString &key);
    void seat(ClientInfo &c, int index, const QString &key);
    bool keyFits(const Seat &s, const QString &key) const;
    void sendSeats(ClientInfo &c);
    void handleStart(ClientInfo &c);
    void handleMarker(ClientInfo &c, const QJsonObject &msg);
    void handleSeed(ClientInfo &c, const QJsonObject &msg);
    bool awaitingSeeds() const;
    void startWhenSeeded();
    void startGame(ClientInfo &c);
    void setSettles(int seat, bool on);
    void sendAudit();
    void handleCommand(ClientInfo &c, const QJsonObject &msg);
    void handleChat(ClientInfo &c, const QJsonObject &msg);
    void handleSave(ClientInfo &c, const QJsonObject &msg);

    QString validateSeat(const QString &name, const QString &marker) const;
    // A connection from the computer the server runs on (see handleHello).
    bool fromThisComputer(const ClientInfo &c) const;
    std::function<bool(int clientId)> m_thisComputer;
    // `wanted` when no seat has it, else the first free piece of the box
    // (`wanted` again when none is).
    QString freeMarker(const QString &wanted) const;
    void sendError(ClientInfo &c, const QString &message);
    void broadcast(const QJsonObject &msg) const;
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
    QString m_gameId;
    // Fair play: the secret committed to, and what the game is checked with.
    QByteArray m_secret;
    bool m_fairDice = true;
    bool m_starting = false; // waiting for the contributions
    int m_startClient = -1;
    QJsonObject m_resumeGame;
    QJsonArray m_contributions;
    QJsonObject m_auditStart;
    QJsonArray m_auditSettles;
    QJsonArray m_auditSteps;
    bool m_audited = false;
    qsizetype m_maxAuditMessage = net::FrameDecoder::MaxFrameSize;
    bool m_keysRequired = true;
    QString m_resumeFingerprint; // of the saved game loaded, until it is started
    QString m_autosave;
    int m_autosavedTurn = -1;
    std::unique_ptr<ai::AiDirector> m_ai;
    std::unique_ptr<net::DiscoveryResponder> m_discovery;
    QFile m_logFile;
};

} // namespace finans::server
