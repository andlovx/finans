// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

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
    bool drawLots = true;       // the order of play is decided by drawing lots
    // Rule a: plots, traffic and amusement places and shares are bought on
    // the bank squares 44–60 and on square 30.
    QList<int> buySquares = defaultBuySquares();
    // The buildings in the box: 8 houses, 6 shops, 3 factories.
    QMap<QString, int> buildingSupply = {{QStringLiteral("house"), 8}, {QStringLiteral("shop"), 6}, {QStringLiteral("factory"), 3}};
    // Rule s: rent reduction per share the payer owns in a built plot.
    int shareDiscountPercent = 10;
    // Rule o: moving into the bank (square 44 onward) pays 1 000 kr per pip
    // of an extra throw.
    int bankEntrySquare = 44;
    Money gratuityPerPip = 1000;
    // Rule m: interest on deposits, on full withdrawal and on square 60.
    int interestPercent = 10;
    // Rule t: prizes of the small draw (square 59); the great draw's are on its card.
    QList<Money> smallDrawPrizes = {10000, 5000, 3000};
    // Rule f: the vehicles in the box, per traffic place (deed id). The
    // Airport has none: its ticket is a flight straight to square 44.
    // The cartel, the rule sheet's optional addition.
    bool cartel = true;
    Money cartelSalary = 1000; // per member, towards the director's salary
    int cartelLaps = 2;        // the director's laps until it is dissolved
    QMap<QString, int> vehicles = {{QStringLiteral("taxi"), 2}, {QStringLiteral("centralstation"), 2}, {QStringLiteral("hamn"), 1}};

    // Rules a and b: purchases, deposits and withdrawals happen on these squares
    // (the bank, 44–60, and the bank branch, 30).
    bool isBuySquare(int square) const { return buySquares.contains(square); }

    QJsonObject toJson() const;
    static Rules fromJson(const QJsonObject &o);
    static Rules loadDefault(); // :/finans/data/rules.json

private:
    static QList<int> defaultBuySquares();
};

} // namespace finans
