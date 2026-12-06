#pragma once

#include "core/types.h"

#include <QJsonObject>
#include <QList>
#include <QMap>

namespace finans {

struct Rules {
    int diceCount = 2;          // the original uses one or two dice
    int minPlayers = 2;
    int maxPlayers = 6;         // six markers in the box
    Money startCash = 13750;    // one note of each value
    bool stopAtStart = true;    // rule x: a lap always ends on square 1
    bool lapBeforeCards = true; // "Spelare skall gå ett varv innan han får taga ett kort första gången"
    int maxMoveChain = 8;       // guards against endless "move to" chains
    // Rule a: plots, traffic and amusement places and shares are bought on
    // the bank squares 44–60 and on square 30.
    QList<int> buySquares = defaultBuySquares();
    // The buildings in the box: 8 houses, 6 shops, 3 factories.
    QMap<QString, int> buildingSupply = {{QStringLiteral("house"), 8}, {QStringLiteral("shop"), 6}, {QStringLiteral("factory"), 3}};
    // Rule s: rent reduction per share the payer owns in a built plot.
    int shareDiscountPercent = 10;

    bool isBuySquare(int square) const { return buySquares.contains(square); }

    QJsonObject toJson() const;
    static Rules fromJson(const QJsonObject &o);
    static Rules loadDefault(); // :/finans/data/rules.json

private:
    static QList<int> defaultBuySquares();
};

} // namespace finans
