// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/strategies/carelessai.h"

namespace finans::ai {

std::optional<Command> CarelessAi::decide(const GameState &state, const Board &board, PlayerId self)
{
    std::optional<Command> cmd = m_inner->decide(state, board, self);
    if (!cmd || m_rng.generateDouble() >= m_slip)
        return cmd;

    switch (cmd->type) {
    case CommandType::BuyProperty:
        if (state.phase == Phase::AwaitBuyDecision) {
            cmd->type = CommandType::DeclineProperty;
            cmd->args = {};
            break;
        }
        [[fallthrough]];
    case CommandType::BuyStock:
    case CommandType::Build:
    case CommandType::BuyBond:
    case CommandType::Deposit:
    case CommandType::Withdraw:
    case CommandType::Redeem:
        // Lets the deal go by: straight on with the turn.
        cmd->type = state.phase == Phase::AwaitRoll ? CommandType::RollDice : CommandType::EndTurn;
        cmd->args = {};
        break;
    case CommandType::PlaceBid: {
        const qint64 amount = cmd->args.value(QStringLiteral("amount")).toInteger();
        if (amount > 0)
            cmd->args.insert(QStringLiteral("amount"), amount < state.auctionMinimum * 2 ? 0 : amount / 2);
        break;
    }
    case CommandType::Choose:
        // Any option but those that cost money (buying a ticket or a bond,
        // paying bail), which the engine refuses without the cash.
        if (!state.choices.isEmpty()) {
            const Choice &c = state.choices.first();
            QStringList options = c.options;
            options.removeIf([&c](const QString &o) { return c.cost(o) > 0; });
            if (!options.isEmpty()) {
                cmd->args.insert(QStringLiteral("option"), options.at(static_cast<int>(m_rng.bounded(options.size()))));
                cmd->args.remove(QStringLiteral("raise"));
            }
        }
        break;
    default:
        break;
    }
    return cmd;
}

} // namespace finans::ai
