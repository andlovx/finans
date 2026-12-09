// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QtGlobal>

namespace finans {

using Money = qint64;      // whole kronor
using PlayerId = int;
inline constexpr PlayerId NoPlayer = -1;

enum class SquareType {
    Blank,
    Start,               // GÅ
    Prison,              // Fängelse
    GoToPrison,          // Gå i fängelse
    Finanstidningen,     // draw a Finanstidningen card (affects all players)
    Borstips,            // draw a Börstips card (affects the drawing player)
    ExtraThrow,          // Gör ett extrakast
    MoveTo,              // Fortsätt till / Gå tillbaka till ruta N
    InheritedLot,        // Ärvd tomt
    Property,            // plots and enterprises that can be bought
    Permit,              // Platsbevis A/B
    DepositCheck,        // "Har Ni 10 000 kr insatt i banken..."
    StockDividendAll,    // Banken ger utdelning på alla aktier
    StockLevy,           // Kontant inbetalning
    BondAuction,         // Banken säljer 1 obligation till högstbjudande
    PayDividendToOthers, // Ge Era medspelare utdelning...
    FreeStock,           // Gratisaktie
    FreeBond,            // Gratisobligation
    SmallBondDraw,       // Lilla obligationsdragningen
    BankDay,             // Square 60: bond purchase, interest, dividend
};

// What the Swedish original calls "tomt" (plot) plus the enterprises.
enum class PropertyKind {
    None,
    Residential, // Hustomt
    Commercial,  // Affärstomt
    Industrial,  // Industritomt
    Enterprise,  // Taxi, Bio, Hamn, ...
};

enum class MoveDirection { Forward, Back, Jump };

// AwaitBids: the bond auction on square 46; every player still in the game bids.
// AwaitChoice: a player (not always the current one) must pick one of the
// options in GameState::choices before the game goes on.
enum class Phase { Lobby, AwaitRoll, AwaitBuyDecision, AwaitEndTurn, GameOver, AwaitBids, AwaitChoice };

enum class DeckType { Finanstidningen, Borstips };

QString toString(SquareType v);
SquareType squareTypeFromString(const QString &s, bool *ok = nullptr);
QString toString(PropertyKind v);
PropertyKind propertyKindFromString(const QString &s, bool *ok = nullptr);
QString toString(MoveDirection v);
MoveDirection moveDirectionFromString(const QString &s, bool *ok = nullptr);
QString toString(Phase v);
Phase phaseFromString(const QString &s, bool *ok = nullptr);
QString toString(DeckType v);
DeckType deckTypeFromString(const QString &s, bool *ok = nullptr);

} // namespace finans
