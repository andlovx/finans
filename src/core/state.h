#pragma once

#include "core/types.h"

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QStringList>

#include <vector>

namespace finans {

struct Player {
    PlayerId id = NoPlayer;
    QString name;
    QString marker; // e.g. "car_blue"
    bool ai = false;

    int position = 1;
    Money cash = 0;
    Money deposit = 0; // insatt kapital i banken
    int skipTurns = 0;
    int laps = 0;
    bool bankrupt = false;

    QStringList stocks;  // StockType ids, one entry per certificate
    QStringList bonds;   // BondType ids
    QStringList permits; // "A", "B"

    QJsonObject toJson() const;
    static Player fromJson(const QJsonObject &o);
};

struct GameState {
    // std::vector rather than QList: the engine hands out references while it
    // emits signals, and implicit sharing could otherwise invalidate them.
    std::vector<Player> players;
    QMap<int, PlayerId> owners;  // square -> owner
    QMap<int, int> buildings;    // square -> number of houses
    int currentIndex = 0;
    Phase phase = Phase::Lobby;
    QList<int> lastDice;
    int turn = 0;
    int pendingSquare = 0; // square offered for purchase
    PlayerId winner = NoPlayer;

    Player *findPlayer(PlayerId id);
    const Player *findPlayer(PlayerId id) const;
    const Player *currentPlayer() const;
    PlayerId currentPlayerId() const;
    PlayerId ownerOf(int square) const { return owners.value(square, NoPlayer); }
    int activePlayerCount() const;

    QJsonObject toJson() const;
    static GameState fromJson(const QJsonObject &o);
};

} // namespace finans
