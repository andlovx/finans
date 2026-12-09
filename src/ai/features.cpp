// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/features.h"

#include <algorithm>

namespace finans::ai {

namespace {
constexpr int PhaseCount = 7; // Phase::Lobby ... Phase::AwaitChoice
constexpr float Money100k = 100000.0f;

float money(Money m)
{
    return std::clamp(static_cast<float>(m) / Money100k, -5.0f, 5.0f);
}
} // namespace

FeatureEncoder::FeatureEncoder(const GameEngine &engine)
{
    const Board &board = engine.board();
    m_boardSize = board.size();
    for (const Square &sq : board.squares()) {
        if (sq.type == SquareType::Property || sq.type == SquareType::InheritedLot)
            m_squares.append(sq.number);
    }
    for (const StockType &st : engine.securities().stocks)
        m_stocks.append(st.id);
    for (const Card &c : engine.deck(DeckType::Finanstidningen).cards()) {
        if (c.staysFaceUp)
            m_headlines.append(c.id);
    }
    m_vehicles = engine.rules().vehicles.keys();
    m_buildings = engine.rules().buildingSupply.keys();

    m_playerSize = 4 + m_boardSize + 3 + 2 + static_cast<int>(m_vehicles.size()) + 5
                   + static_cast<int>(m_stocks.size()) + 1 + 2;
    const int game = PhaseCount + 2 + 2 + static_cast<int>(m_headlines.size()) + 1
                     + static_cast<int>(m_buildings.size()) + 2;
    const int squares = static_cast<int>(m_squares.size()) * (Slots + 1 + 3);
    m_size = game + Slots * m_playerSize + squares;
}

std::vector<float> FeatureEncoder::encode(const GameEngine &engine, PlayerId self) const
{
    const GameState &s = engine.state();
    std::vector<float> f;
    f.reserve(static_cast<std::size_t>(m_size));
    const auto flag = [&f](bool b) { f.push_back(b ? 1.0f : 0.0f); };

    // Players in turn order from self.
    const int n = static_cast<int>(s.players.size());
    int selfIndex = 0;
    for (int i = 0; i < n; ++i) {
        if (s.players[static_cast<std::size_t>(i)].id == self)
            selfIndex = i;
    }
    const auto slotOf = [&](PlayerId id) {
        for (int k = 0; k < n; ++k) {
            if (s.players[static_cast<std::size_t>((selfIndex + k) % n)].id == id)
                return k;
        }
        return -1;
    };

    // The game
    for (int i = 0; i < PhaseCount; ++i)
        flag(static_cast<int>(s.phase) == i);
    flag(s.actor() == self);
    flag(s.currentPlayerId() == self);
    f.push_back(std::min(1.0f, static_cast<float>(s.turn) / 1000.0f));
    f.push_back(static_cast<float>(s.activePlayerCount()) / Slots);
    for (const QString &id : m_headlines)
        flag(s.headline == id);
    flag(s.headline.isEmpty() || !m_headlines.contains(s.headline));
    for (const QString &type : m_buildings) {
        const int supply = engine.rules().buildingSupply.value(type, 1);
        f.push_back(supply > 0 ? static_cast<float>(engine.buildingsLeft(type)) / supply : 0.0f);
    }
    flag(s.bondPurchase);
    flag(s.cartel.active());

    // The players
    for (int k = 0; k < Slots; ++k) {
        if (k >= n) {
            f.insert(f.end(), static_cast<std::size_t>(m_playerSize), 0.0f);
            continue;
        }
        const Player &p = s.players[static_cast<std::size_t>((selfIndex + k) % n)];
        flag(true);
        flag(p.bankrupt);
        f.push_back(money(p.cash));
        f.push_back(money(p.deposit));
        for (int sq = 1; sq <= m_boardSize; ++sq)
            flag(p.position == sq);
        f.push_back(std::min(1.0f, static_cast<float>(p.laps) / 10.0f));
        f.push_back(std::min(1.0f, static_cast<float>(p.skipTurns) / 3.0f));
        flag(engine.inPrison(p));
        flag(p.permits.contains(QStringLiteral("A")));
        flag(p.permits.contains(QStringLiteral("B")));
        for (const QString &v : m_vehicles)
            flag(p.vehicle == v);
        f.push_back(static_cast<float>(p.cards.size()) / 2.0f);
        f.push_back(money(p.bail));
        f.push_back(money(p.bill));
        f.push_back(money(p.billDue));
        flag(p.prisonPending);
        for (const QString &id : m_stocks)
            f.push_back(static_cast<float>(p.stocks.count(id)));
        f.push_back(static_cast<float>(p.bonds.size()) / 12.0f);
        flag(s.cartel.has(p.id));
        flag(s.cartel.director == p.id);
    }

    // The squares
    for (int sq : m_squares) {
        const PlayerId owner = s.ownerOf(sq);
        const int slot = owner == NoPlayer ? -1 : slotOf(owner);
        flag(slot < 0);
        for (int k = 0; k < Slots; ++k)
            flag(slot == k);
        flag(s.buildings.value(sq, 0) > 0);
        flag(s.mortgages.contains(sq));
        f.push_back(money(s.pools.value(sq, 0)));
    }
    return f;
}

} // namespace finans::ai
