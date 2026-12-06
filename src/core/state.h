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

// Something the current player may do now, worked out by the engine so that
// clients and computer players need not know the rules.
struct Offer {
    QString kind;      // "plot", "stock" or "build"
    int square = 0;    // plot and build
    QString stock;     // stock: share id
    QString building;  // build: house, shop or factory
    Money price = 0;

    QJsonObject toJson() const;
    static Offer fromJson(const QJsonObject &o);
};

struct GameState {
    // std::vector rather than QList: the engine hands out references while it
    // emits signals, and implicit sharing could otherwise invalidate them.
    std::vector<Player> players;
    QMap<int, PlayerId> owners;  // square -> owner
    QMap<int, int> buildings;    // square -> 1 when built on (one building per plot)
    int currentIndex = 0;
    Phase phase = Phase::Lobby;
    QList<int> lastDice;
    int turn = 0;
    int pendingSquare = 0; // square offered for purchase (Sports cabin)
    QList<int> turnSquares; // squares the current player passed or stopped on this turn
    QList<Offer> purchases; // what the current player may buy from the bank now
    QList<Offer> builds;    // where the current player may build now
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
