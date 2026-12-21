// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "net/gameclient.h"

#include "core/protocol.h"

#include <QJsonArray>

namespace finans::net {

GameClient::GameClient(QObject *parent)
    : QObject(parent)
{
}

GameClient::~GameClient() = default;

void GameClient::connectToServer(const QString &host, quint16 port, const QString &clientName)
{
    disconnectFromServer();
    m_name = clientName;
    auto *socket = new QTcpSocket;
    m_connection = new Connection(socket, this);
    connect(m_connection, &Connection::messageReceived, this, &GameClient::onMessage);
    connect(m_connection, &Connection::disconnected, this, [this] {
        m_clientId = -1;
        emit disconnected();
    });
    connect(m_connection, &Connection::protocolError, this, &GameClient::errorOccurred);
    connect(socket, &QTcpSocket::connected, this, [this] {
        m_connection->send(protocol::makeMessage(protocol::Hello,
            {{QStringLiteral("version"), protocol::Version}, {QStringLiteral("name"), m_name}}));
    });
    connect(socket, &QTcpSocket::errorOccurred, this, [this, socket](QAbstractSocket::SocketError) {
        emit errorOccurred(socket->errorString());
    });
    socket->connectToHost(host, port);
}

void GameClient::disconnectFromServer()
{
    if (m_connection) {
        m_connection->disconnect(this);
        m_connection->close();
        m_connection->deleteLater();
    }
    m_connection = nullptr;
    m_clientId = -1;
    m_gameId.clear();
    m_host = false;
    m_players.clear();
}

bool GameClient::isConnected() const
{
    return m_connection && m_connection->socket()->state() == QAbstractSocket::ConnectedState;
}

void GameClient::join(const QString &name, const QString &marker, const QString &key)
{
    QJsonObject msg{{QStringLiteral("name"), name}, {QStringLiteral("marker"), marker}};
    if (!key.isEmpty())
        msg.insert(QStringLiteral("key"), key);
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::Join, msg));
}

void GameClient::addAi(const QString &name, const QString &marker, const QString &level)
{
    QJsonObject msg{{QStringLiteral("name"), name}, {QStringLiteral("marker"), marker}};
    if (!level.isEmpty())
        msg.insert(QStringLiteral("level"), level);
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::AddAi, msg));
}

void GameClient::startGame()
{
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::Start));
}

void GameClient::sendCommand(const Command &cmd)
{
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::CommandMsg, cmd.toJson()));
}

void GameClient::sendChat(const QString &text, const QList<PlayerId> &to)
{
    QJsonArray recipients;
    for (PlayerId id : to)
        recipients.append(id);
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::Chat, {{QStringLiteral("text"), text},
                                                                  {QStringLiteral("to"), recipients}}));
}

void GameClient::requestSave(const QString &name)
{
    if (m_connection)
        m_connection->send(protocol::makeMessage(protocol::Save, {{QStringLiteral("name"), name}}));
}

void GameClient::onMessage(const QJsonObject &msg)
{
    const QString type = msg.value(QStringLiteral("type")).toString();
    if (type == protocol::Welcome) {
        m_clientId = msg.value(QStringLiteral("clientId")).toInt();
        m_host = msg.value(QStringLiteral("host")).toBool();
        m_gameId = msg.value(QStringLiteral("game")).toString();
        emit welcomed(m_host);
    } else if (type == protocol::Joined) {
        emit joined(msg.value(QStringLiteral("seat")).toInt(), msg.value(QStringLiteral("name")).toString(),
                    msg.value(QStringLiteral("key")).toString());
    } else if (type == protocol::Lobby) {
        emit lobbyReceived(msg);
    } else if (type == protocol::Seats) {
        m_players.clear();
        for (const QJsonValue &v : msg.value(QStringLiteral("players")).toArray())
            m_players.append(v.toInt());
        emit seatsReceived(m_players);
    } else if (type == protocol::State) {
        emit stateReceived(msg.value(QStringLiteral("state")).toObject());
    } else if (type == protocol::Event) {
        emit eventReceived(msg.value(QStringLiteral("event")).toObject());
    } else if (type == protocol::Chat) {
        emit chatReceived(msg);
    } else if (type == protocol::Saved) {
        emit saved(msg.value(QStringLiteral("save")).toObject());
    } else if (type == protocol::Fingerprint) {
        emit fingerprintReceived(msg.value(QStringLiteral("game")).toString(), msg.value(QStringLiteral("fingerprint")).toString());
    } else if (type == protocol::Error) {
        emit errorOccurred(msg.value(QStringLiteral("message")).toString());
    }
}

} // namespace finans::net
