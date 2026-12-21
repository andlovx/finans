// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QJsonObject>
#include <QString>

#include <functional>

// What this computer knows of the games played at it, by game id
// (GameServer::gameId()): the keys of the seats its players took, to take
// them again in a saved game or after leaving, and the fingerprints of the
// saves made while it was at the table, to tell a save that was changed.
// Kept in one JSON file; the games used longest ago are dropped.
class GameRecords
{
public:
    explicit GameRecords(QString path) : m_path(std::move(path)) {}

    // The key of the seat of the player with this name (any case), or empty.
    QString key(const QString &game, const QString &name) const;
    void keepKey(const QString &game, const QString &name, const QString &key);
    void keepFingerprint(const QString &game, const QString &fingerprint);
    // Whether this computer was at the table of the game.
    bool knows(const QString &game) const;
    bool sawSave(const QString &game, const QString &fingerprint) const;

    static constexpr int MaxGames = 100;
    static constexpr int MaxFingerprints = 500; // a game saved every turn

private:
    QJsonObject read() const;
    void write(QJsonObject games) const;
    void update(const QString &game, const std::function<void(QJsonObject &)> &change);

    QString m_path;
};
