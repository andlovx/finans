// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/command.h"
#include "net/connection.h"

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
    QList<PlayerId> players() const { return m_players; }
    bool controls(PlayerId id) const { return m_players.contains(id); }

    void join(const QString &name, const QString &marker);
    // `level` empty: the server's default level.
    void addAi(const QString &name, const QString &marker, const QString &level = {});
    void startGame();
    void sendCommand(const Command &cmd);
    // To everyone when `to` is empty, else to those players only.
    void sendChat(const QString &text, const QList<PlayerId> &to = {});
    // Host only: asks the server for a save file of the game, see saved().
    void requestSave(const QString &name);

signals:
    void welcomed(bool host);
    void joined(int seat);
    void disconnected();
    void errorOccurred(const QString &message);
    void lobbyReceived(const QJsonObject &lobby);
    void seatsReceived(const QList<PlayerId> &players);
    void stateReceived(const QJsonObject &state);
    void eventReceived(const QJsonObject &event);
    void chatReceived(const QJsonObject &message);
    void saved(const QJsonObject &save);

private:
    void onMessage(const QJsonObject &msg);

    QPointer<Connection> m_connection;
    QString m_name;
    int m_clientId = -1;
    bool m_host = false;
    QList<PlayerId> m_players;
};

} // namespace finans::net
