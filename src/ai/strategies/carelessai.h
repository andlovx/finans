// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aistrategy.h"

#include <QRandomGenerator>

#include <memory>

namespace finans::ai {

// Plays like another strategy, but now and then carelessly: lets a deal go
// by (no buying, building, banking or redeeming that time), turns down a plot
// it could buy, bids low, or picks any of the options of a choice. Every
// command it sends is still one the engine accepts.
class CarelessAi : public AiStrategy
{
public:
    // `slip`: the chance (0-1) of a careless decision each time it acts.
    CarelessAi(std::shared_ptr<AiStrategy> inner, double slip, quint32 seed)
        : m_inner(std::move(inner)), m_slip(slip), m_rng(seed)
    {
    }
    QString name() const override { return QStringLiteral("careless ") + m_inner->name(); }
    std::optional<Command> decide(const GameState &state, const Board &board, PlayerId self) override;

private:
    std::shared_ptr<AiStrategy> m_inner;
    double m_slip;
    QRandomGenerator m_rng;
};

} // namespace finans::ai
