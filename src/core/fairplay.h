// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

// Provably fair dice. The server commits to a secret by showing its hash
// before anyone joins; every player's computer commits to a contribution of
// its own when it joins, and shows it when the game starts. The dice and
// the shuffles come from the hash of the secret and all the contributions,
// so neither the host nor any one player can choose them. When the game is
// over the server shows its secret and every command of the game, and each
// computer plays the game through again and compares it with what it saw:
// the dice, the cards and the rules. See docs/PROTOCOL.md ("Fair play").
namespace finans::fairplay {

// Hex SHA-256.
QString hash(const QByteArray &bytes);
// 32 random bytes from the system's generator. Everything the server and
// the client draw goes through here: the secret, the contributions, the
// server's seed, game ids and seat keys.
QByteArray randomBytes();
// For tests: from here on randomBytes() gives the same bytes in the same
// order every time, from this seed, so that a test plays the same game on
// every run.
void setTestSeed(quint32 seed);
// The engine's seed (GameEngine::reseed()): the SHA-256 of the secret and
// the contributions, in the order given.
QByteArray seed(const QByteArray &secret, const QList<QByteArray> &contributions);
// What a save's game is: the hex SHA-256 of it as compact JSON.
QString fingerprint(const QJsonObject &game);

// What a player's computer saw of a game.
struct Record {
    QString commitment;          // the hash of the server's secret, when it gave its contribution
    QByteArray contribution;     // its own; empty for a spectator
    QString fingerprint;         // of the saved game it went on from, from the lobby; empty for a new game
    QList<QJsonObject> events;   // every event from the start (or the resumption)
    QJsonObject state;           // the last state
    bool recording = false;      // it was there from the start
};

enum class Verdict {
    Fair,
    WrongSecret,         // not the secret it committed to
    ContributionMissing, // this computer's contribution was not used
    OtherSave,           // not the saved game the lobby showed
    CannotReplay,        // the audit does not make a game
    EventsDiffer,        // played through again, an event differs (or is missing)
    StateDiffers,        // played through again, it ends in another state
};

struct Check {
    Verdict verdict = Verdict::Fair;
    int event = -1;   // EventsDiffer: the first that differs, from 0
    QString type;     // its type, as seen (or as played through again)
    // For finding out why: EventsDiffer, that event as seen and as played
    // through again (empty if missing); StateDiffers, the two states.
    QJsonObject seen;
    QJsonObject replayed;
};

// A failed check written down, to find out why it failed: the verdict and
// what differs, the audit, and what this computer saw.
QJsonObject report(const Check &check, const QJsonObject &audit, const Record &record);

// The audit, as the server sends it at the end of the game:
// {secret, contributions, start: {game} or {rules, players}, settles, steps}.
Check verify(const QJsonObject &audit, const Record &record);

} // namespace finans::fairplay
