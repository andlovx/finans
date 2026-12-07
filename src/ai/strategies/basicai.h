#pragma once

#include "ai/aistrategy.h"

namespace finans::ai {

// Simple rule-based player: builds and buys from the bank (most expensive
// first) while keeping a cash reserve, buys the Sports cabin, rolls and ends
// the turn.
class BasicAi : public AiStrategy
{
public:
    explicit BasicAi(Money reserve = 3000) : m_reserve(reserve) {}
    QString name() const override { return QStringLiteral("basic"); }
    std::optional<Command> decide(const GameState &state, const Board &board, PlayerId self) override;

private:
    Money m_reserve;
};

} // namespace finans::ai
