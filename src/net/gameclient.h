// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/command.h"
#include "core/fairplay.h"
#include "net/connection.h"

#include <QJsonArray>
#include <QList>
#include <QObject>
#include <QPointer>

namespace finans::net {

// One connection to a game server. In a hot-seat game every local player owns
// its own GameClient, which keeps the server authoritative over who may act.
class GameClient : public QObject
{
    Q_OBJECT

public:
    explicit GameClient(QObject *parent = nullptr);
    ~GameClient() override;

    void connectToServer(const QString &host, quint16 port, const QString &clientName);
    void disconnectFromServer();

    bool isConnected() const;
    bool isWelcomed() const { return m_clientId >= 0; }
    bool isHost() const { return m_host; }
    int clientId() const { return m_clientId; }
    // The table's game, from the welcome: see GameServer::gameId().
    QString gameId() const { return m_gameId; }
    // Fair play: what this connection saw of the game, to check its audit
    // with (see auditReceived()).
    const fairplay::Record &fairRecord() const { return m_record; }
    QList<PlayerId> players() const { return m_players; }
    bool controls(PlayerId id) const { return m_players.contains(id); }

    // `key`: the seat's key, to take back a seat of a saved game or one
    // the computer took over (see joined()).
    void join(const QString &name, const QString &marker, const QString &key = {});
    // `level` empty: the server's default level.
    void addAi(const QString &name, const QString &marker, const QString &level = {});
    void startGame();
    // In the lobby: seat `seat` (one of this connection's, or a computer's
    // for the host) takes the free piece `marker`.
    void setMarker(int seat, const QString &marker);
    void sendCommand(const Command &cmd);
    // To everyone when `to` is empty, else to those players only.
    void sendChat(const QString &text, const QList<PlayerId> &to = {});
    // The screen still shows what happened, or no longer.
    void sendBusy(bool busy);
    // Host only: asks the server for a save file of the game, see saved().
    void requestSave(const QString &name);

signals:
    void welcomed(bool host);
    // `key`: the seat's key, for this computer to keep.
    void joined(int seat, const QString &name, const QString &key);
    void disconnected();
    void errorOccurred(const QString &message);
    void lobbyReceived(const QJsonObject &lobby);
    void seatsReceived(const QList<PlayerId> &players);
    void stateReceived(const QJsonObject &state);
    void eventReceived(const QJsonObject &event);
    void chatReceived(const QJsonObject &message);
    void saved(const QJsonObject &save);
    // A save of this game was made: what it is (GameServer::fingerprint()).
    void fingerprintReceived(const QString &game, const QString &fingerprint);
    // The game is over: everything to check it with (fairplay::verify()).
    void auditReceived(const QJsonObject &audit);

private:
    void onMessage(const QJsonObject &msg);

    QPointer<Connection> m_connection;
    QString m_name;
    int m_clientId = -1;
    QString m_gameId;
    // Fair play.
    QByteArray m_contribution; // to the dice, committed to in join
    QString m_serverCommit;    // the latest the server showed
    QString m_commitShown;     // the one it showed when we gave ours
    QString m_lobbyFingerprint;
    fairplay::Record m_record;
    QJsonArray m_auditSteps; // the first steps of an audit, from auditSteps
    bool m_host = false;
    QList<PlayerId> m_players;
};

} // namespace finans::net
