#include "ai/basicai.h"

namespace finans::ai {

namespace {
// The most expensive offer the player can take and still keep `reserve`.
const Offer *bestAffordable(const QList<Offer> &offers, Money cash, Money reserve)
{
    const Offer *best = nullptr;
    for (const Offer &o : offers) {
        if (cash - o.price >= reserve && (!best || o.price > best->price))
            best = &o;
    }
    return best;
}
} // namespace

std::optional<Command> BasicAi::decide(const GameState &state, const Board &board, PlayerId self)
{
    const Player *me = state.findPlayer(self);
    if (!me || state.currentPlayerId() != self)
        return std::nullopt;

    Command cmd;
    cmd.player = self;
    switch (state.phase) {
    case Phase::AwaitRoll:
    case Phase::AwaitEndTurn:
        // Build first (buildings multiply the rent), then buy from the bank.
        if (const Offer *o = bestAffordable(state.builds, me->cash, m_reserve)) {
            cmd.type = CommandType::Build;
            cmd.args.insert(QStringLiteral("square"), o->square);
            return cmd;
        }
        if (const Offer *o = bestAffordable(state.purchases, me->cash, m_reserve)) {
            if (o->kind == QLatin1StringView("stock")) {
                cmd.type = CommandType::BuyStock;
                cmd.args.insert(QStringLiteral("stock"), o->stock);
            } else {
                cmd.type = CommandType::BuyProperty;
                cmd.args.insert(QStringLiteral("square"), o->square);
            }
            return cmd;
        }
        cmd.type = state.phase == Phase::AwaitRoll ? CommandType::RollDice : CommandType::EndTurn;
        return cmd;
    case Phase::AwaitBuyDecision: {
        const Square &sq = board.square(state.pendingSquare);
        cmd.type = me->cash - sq.price >= 0 ? CommandType::BuyProperty : CommandType::DeclineProperty;
        return cmd;
    }
    case Phase::Lobby:
    case Phase::GameOver:
        break;
    }
    return std::nullopt;
}

} // namespace finans::ai
