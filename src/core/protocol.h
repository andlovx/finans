// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Wire protocol shared by server and clients. See docs/PROTOCOL.md.

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace finans::protocol {

inline constexpr int Version = 4;
inline constexpr quint16 DefaultTcpPort = 45454;
inline constexpr quint16 DiscoveryPort = 45455;
inline const QByteArray DiscoveryQuery = QByteArrayLiteral("FINANS_DISCOVER_V1");

// Client -> server
inline const QString Hello = QStringLiteral("hello");        // {version, name}
inline const QString Join = QStringLiteral("join");          // {name, marker, key, commit}  (key: the seat's, to take it back; commit: of the contribution to the dice)
inline const QString AddAi = QStringLiteral("addAi");        // {name, marker, level}  (host only; level: "easy", "normal", ...)
inline const QString Start = QStringLiteral("start");        // {}              (host only)
inline const QString MarkerMsg = QStringLiteral("marker");   // {seat, marker}  (in the lobby: a seat of this connection's, or a computer's for the host, takes a free piece)
inline const QString CommandMsg = QStringLiteral("command"); // {command, player, args}
inline const QString Chat = QStringLiteral("chat");          // {text, to:[playerId...]}  (no or empty "to": everyone)
inline const QString Save = QStringLiteral("save");          // {name}          (host only, while the game is on)
inline const QString SeedMsg = QStringLiteral("seed");       // {value}  (reply to seedRequest: the contribution committed to in join)
inline const QString Busy = QStringLiteral("busy");          // {busy}  (the screen still shows what happened: computer players wait)
inline constexpr int MaxChatLength = 500;

// The pieces in the box. A player who joins with a piece already taken gets
// the first free one.
inline const QStringList Markers{QStringLiteral("car_blue"),  QStringLiteral("car_yellow"), QStringLiteral("train_clear"),
                                 QStringLiteral("train_red"), QStringLiteral("boat_teal"),  QStringLiteral("plane_orange")};

// Server -> client
inline const QString Welcome = QStringLiteral("welcome");    // {clientId, host, serverName, game, seedCommit}
inline const QString Joined = QStringLiteral("joined");      // {seat, name, key}  (reply to join, not to addAi)
inline const QString Lobby = QStringLiteral("lobby");        // {seats:[{name, marker, ai, clientId, level, keyed}], started, resumed, game, fingerprint, seedCommit}
inline const QString Seats = QStringLiteral("seats");        // {players:[playerId...]} - sent at game start, and on taking a seat back
inline const QString Event = QStringLiteral("event");        // {event:{type,...}}
inline const QString State = QStringLiteral("state");        // {state:{...}}
inline const QString Error = QStringLiteral("error");        // {message}
inline const QString Saved = QStringLiteral("saved");        // {save}  (reply to save: a save file, as finans-server --save writes)
inline const QString Fingerprint = QStringLiteral("fingerprint"); // {game, fingerprint}  (to everyone, whenever a save is made)
// Fair play (core/fairplay.h)
inline const QString SeedRequest = QStringLiteral("seedRequest"); // {}  (at the start, to each connection with a seat: show your contribution)
inline const QString SeedsUsed = QStringLiteral("seedsUsed");     // {commitment, contributions:[hex...]}  (the game starts with these)
inline const QString Audit = QStringLiteral("audit");             // {secret, contributions, start, settles, steps}  (when the game is over)
inline const QString AuditSteps = QStringLiteral("auditSteps");   // {steps}  (the first steps of an audit too big for one message; the audit has the rest)
// chat, server -> client: {id, from, fromName, text, to:[playerId...]}; "from" is -1 for a spectator

inline QJsonObject makeMessage(const QString &type, QJsonObject payload = {})
{
    payload.insert(QStringLiteral("type"), type);
    return payload;
}

} // namespace finans::protocol
