// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Wire protocol shared by server and clients. See docs/PROTOCOL.md.

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace finans::protocol {

inline constexpr int Version = 1;
inline constexpr quint16 DefaultTcpPort = 45454;
inline constexpr quint16 DiscoveryPort = 45455;
inline const QByteArray DiscoveryQuery = QByteArrayLiteral("FINANS_DISCOVER_V1");

// Client -> server
inline const QString Hello = QStringLiteral("hello");        // {version, name}
inline const QString Join = QStringLiteral("join");          // {name, marker}
inline const QString AddAi = QStringLiteral("addAi");        // {name, marker, level}  (host only; level: "easy", "normal", ...)
inline const QString Start = QStringLiteral("start");        // {}              (host only)
inline const QString CommandMsg = QStringLiteral("command"); // {command, player, args}
inline const QString Chat = QStringLiteral("chat");          // {text, to:[playerId...]}  (no or empty "to": everyone)
inline const QString Save = QStringLiteral("save");          // {name}          (host only, while the game is on)
inline constexpr int MaxChatLength = 500;

// Server -> client
inline const QString Welcome = QStringLiteral("welcome");    // {clientId, host, serverName}
inline const QString Joined = QStringLiteral("joined");      // {seat}  (reply to join, not to addAi)
inline const QString Lobby = QStringLiteral("lobby");        // {seats:[{name, marker, ai, clientId, level}], started}
inline const QString Seats = QStringLiteral("seats");        // {players:[playerId...]} - sent at game start
inline const QString Event = QStringLiteral("event");        // {event:{type,...}}
inline const QString State = QStringLiteral("state");        // {state:{...}}
inline const QString Error = QStringLiteral("error");        // {message}
inline const QString Saved = QStringLiteral("saved");        // {save}  (reply to save: a save file, as finans-server --save writes)
// chat, server -> client: {id, from, fromName, text, to:[playerId...]}; "from" is -1 for a spectator

inline QJsonObject makeMessage(const QString &type, QJsonObject payload = {})
{
    payload.insert(QStringLiteral("type"), type);
    return payload;
}

} // namespace finans::protocol
