// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aistrategy.h"

namespace finans::ai {

// Simple rule-based player: builds and buys from the bank (most expensive
// first) while keeping a cash reserve, buys the Sports cabin, rolls and ends
// the turn. At the bond auction it bids `bidShare` of what the best bond for
// sale is worth in the draws, give or take a fifth.
class BasicAi : public AiStrategy
{
public:
    explicit BasicAi(Money reserve = 3000, double bidShare = 0.5) : m_reserve(reserve), m_bidShare(bidShare) {}
    QString name() const override { return QStringLiteral("basic"); }
    std::optional<Command> decide(const GameState &state, const Board &board, PlayerId self) override;

    // The sealed bid at the bond auction (Phase::AwaitBids).
    Money bid(const GameState &state, PlayerId self) const;

private:
    Money m_reserve;
    double m_bidShare;
};

} // namespace finans::ai
