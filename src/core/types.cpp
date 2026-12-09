// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/types.h"

#include <array>
#include <utility>

namespace finans {
namespace {

template <typename E, std::size_t N>
using Table = std::array<std::pair<E, const char *>, N>;

template <typename E, std::size_t N>
QString nameOf(const Table<E, N> &table, E value)
{
    for (const auto &[e, name] : table) {
        if (e == value)
            return QString::fromLatin1(name);
    }
    return {};
}

template <typename E, std::size_t N>
E valueOf(const Table<E, N> &table, const QString &s, E fallback, bool *ok)
{
    for (const auto &[e, name] : table) {
        if (s == QLatin1StringView(name)) {
            if (ok)
                *ok = true;
            return e;
        }
    }
    if (ok)
        *ok = false;
    return fallback;
}

constexpr Table<SquareType, 20> kSquareTypes{{
    {SquareType::Blank, "blank"},
    {SquareType::Start, "start"},
    {SquareType::Prison, "prison"},
    {SquareType::GoToPrison, "goToPrison"},
    {SquareType::Finanstidningen, "finanstidningen"},
    {SquareType::Borstips, "borstips"},
    {SquareType::ExtraThrow, "extraThrow"},
    {SquareType::MoveTo, "moveTo"},
    {SquareType::InheritedLot, "inheritedLot"},
    {SquareType::Property, "property"},
    {SquareType::Permit, "permit"},
    {SquareType::DepositCheck, "depositCheck"},
    {SquareType::StockDividendAll, "stockDividendAll"},
    {SquareType::StockLevy, "stockLevy"},
    {SquareType::BondAuction, "bondAuction"},
    {SquareType::PayDividendToOthers, "payDividendToOthers"},
    {SquareType::FreeStock, "freeStock"},
    {SquareType::FreeBond, "freeBond"},
    {SquareType::SmallBondDraw, "smallBondDraw"},
    {SquareType::BankDay, "bankDay"},
}};

constexpr Table<PropertyKind, 5> kPropertyKinds{{
    {PropertyKind::None, ""},
    {PropertyKind::Residential, "residential"},
    {PropertyKind::Commercial, "commercial"},
    {PropertyKind::Industrial, "industrial"},
    {PropertyKind::Enterprise, "enterprise"},
}};

constexpr Table<MoveDirection, 3> kDirections{{
    {MoveDirection::Forward, "forward"},
    {MoveDirection::Back, "back"},
    {MoveDirection::Jump, "jump"},
}};

constexpr Table<Phase, 7> kPhases{{
    {Phase::Lobby, "lobby"},
    {Phase::AwaitRoll, "awaitRoll"},
    {Phase::AwaitBuyDecision, "awaitBuyDecision"},
    {Phase::AwaitEndTurn, "awaitEndTurn"},
    {Phase::GameOver, "gameOver"},
    {Phase::AwaitBids, "awaitBids"},
    {Phase::AwaitChoice, "awaitChoice"},
}};

constexpr Table<DeckType, 2> kDecks{{
    {DeckType::Finanstidningen, "finanstidningen"},
    {DeckType::Borstips, "borstips"},
}};

} // namespace

QString toString(SquareType v) { return nameOf(kSquareTypes, v); }
SquareType squareTypeFromString(const QString &s, bool *ok) { return valueOf(kSquareTypes, s, SquareType::Blank, ok); }
QString toString(PropertyKind v) { return nameOf(kPropertyKinds, v); }
PropertyKind propertyKindFromString(const QString &s, bool *ok) { return valueOf(kPropertyKinds, s, PropertyKind::None, ok); }
QString toString(MoveDirection v) { return nameOf(kDirections, v); }
MoveDirection moveDirectionFromString(const QString &s, bool *ok) { return valueOf(kDirections, s, MoveDirection::Forward, ok); }
QString toString(Phase v) { return nameOf(kPhases, v); }
Phase phaseFromString(const QString &s, bool *ok) { return valueOf(kPhases, s, Phase::Lobby, ok); }
QString toString(DeckType v) { return nameOf(kDecks, v); }
DeckType deckTypeFromString(const QString &s, bool *ok) { return valueOf(kDecks, s, DeckType::Finanstidningen, ok); }

} // namespace finans
