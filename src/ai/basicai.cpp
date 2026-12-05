#include "ai/basicai.h"

namespace finans::ai {

std::optional<Command> BasicAi::decide(const GameState &state, const Board &board, PlayerId self)
{
    const Player *me = state.findPlayer(self);
    if (!me || state.currentPlayerId() != self)
        return std::nullopt;

    Command cmd;
    cmd.player = self;
    switch (state.phase) {
    case Phase::AwaitRoll:
        cmd.type = CommandType::RollDice;
        return cmd;
    case Phase::AwaitBuyDecision: {
        const Square &sq = board.square(state.pendingSquare);
        cmd.type = me->cash - sq.price >= m_reserve ? CommandType::BuyProperty : CommandType::DeclineProperty;
        return cmd;
    }
    case Phase::AwaitEndTurn:
        cmd.type = CommandType::EndTurn;
        return cmd;
    case Phase::Lobby:
    case Phase::GameOver:
        break;
    }
    return std::nullopt;
}

} // namespace finans::ai
