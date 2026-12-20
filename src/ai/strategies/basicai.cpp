// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/strategies/basicai.h"

namespace finans::ai {

namespace {
// The most expensive offer the player can take and still keep `reserve`.
const Offer *bestAffordable(const QList<Offer> &offers, Money cash, Money reserve, const char *kind = nullptr)
{
    const Offer *best = nullptr;
    for (const Offer &o : offers) {
        if (kind && o.kind != QLatin1StringView(kind))
            continue;
        if (cash - o.price >= reserve && (!best || o.price > best->price))
            best = &o;
    }
    return best;
}
} // namespace

std::optional<Command> BasicAi::decide(const GameState &state, const Board &board, PlayerId self)
{
    const Player *me = state.findPlayer(self);
    if (!me)
        return std::nullopt;

    Command cmd;
    cmd.player = self;

    // The bond auction: a modest sealed bid if there is money to spare.
    if (state.phase == Phase::AwaitBids) {
        if (!state.auctionBidders.contains(self))
            return std::nullopt;
        const Money spare = me->cash - m_reserve;
        cmd.type = CommandType::PlaceBid;
        cmd.args.insert(QStringLiteral("amount"), spare >= state.auctionMinimum ? qMin<Money>(spare, 2000) : 0);
        return cmd;
    }
    // Choices: simple, safe answers.
    if (state.phase == Phase::AwaitChoice) {
        if (state.choices.isEmpty() || state.choices.first().player != self)
            return std::nullopt;
        const Choice &c = state.choices.first();
        const Money price = c.data.value(QStringLiteral("price")).toInteger();
        auto pick = [&](const char *yes, const char *no, bool take) {
            return QString::fromLatin1(take && c.options.contains(QLatin1StringView(yes)) ? yes : no);
        };
        // Too little cash for a ticket: borrow, when the engine's suggestion
        // is loans alone (rule b); nothing is sold for a ticket.
        bool borrow = false;
        if (c.kind == QLatin1StringView("buyTicket") && me->cash < price && !c.plan.isEmpty()) {
            Money raised = 0;
            borrow = true;
            for (const Offer &o : c.plan) {
                raised += o.price;
                borrow = borrow && o.kind == QLatin1StringView("mortgage");
            }
            borrow = borrow && me->cash + raised >= price;
        }
        QString option;
        if (c.kind == QLatin1StringView("sellTicket"))
            option = QStringLiteral("sell");
        else if (c.kind == QLatin1StringView("buyTicket"))
            option = pick("buy", "refuse", borrow || me->cash - price >= m_reserve);
        else if (c.kind == QLatin1StringView("sellPermit")) // a site permit, for a good price
            option = pick("sell", "refuse", price >= 3000);
        else if (c.kind == QLatin1StringView("buyBond"))
            option = pick("buy", "skip", me->cash - price >= m_reserve);
        else if (c.kind == QLatin1StringView("drawBond")) {
            // Before a draw: the number most likely to win, 7 the likeliest
            // sum of two dice, if the reserve allows.
            option = QStringLiteral("skip");
            if (me->cash - price >= m_reserve) {
                int best = 99;
                for (const QString &o : c.options) {
                    const int n = o.section(QLatin1Char('-'), 1).toInt();
                    if (n > 0 && qAbs(n - 7) < best) {
                        best = qAbs(n - 7);
                        option = o;
                    }
                }
            }
        } else if (c.kind == QLatin1StringView("bail"))
            option = pick("pay", "prison", me->cash - c.data.value(QStringLiteral("bail")).toInteger() >= m_reserve);
        else if (c.kind == QLatin1StringView("harbourStep"))
            option = QStringLiteral("plus");
        else if (c.kind == QLatin1StringView("moveDirection"))
            option = QStringLiteral("forward");
        else if (c.kind == QLatin1StringView("joinCartel"))
            option = QStringLiteral("join"); // against the leader
        else if (c.kind == QLatin1StringView("cabinShortcut"))
            option = QStringLiteral("stay");
        else
            option = c.options.isEmpty() ? QString() : c.options.last(); // freeSteps: the most; ownPlot: any
        cmd.type = CommandType::Choose;
        cmd.args.insert(QStringLiteral("option"), option);
        if (borrow && option == QLatin1StringView("buy"))
            cmd.args.insert(QStringLiteral("raise"), true);
        return cmd;
    }
    if (state.currentPlayerId() != self)
        return std::nullopt;

    switch (state.phase) {
    case Phase::AwaitRoll:
    case Phase::AwaitEndTurn: {
        // Redeem mortgages when comfortably off (only offered before throwing).
        if (const Offer *o = bestAffordable(state.loans, me->cash, 2 * m_reserve, "redeem")) {
            cmd.type = CommandType::Redeem;
            cmd.args.insert(QStringLiteral("square"), o->square);
            return cmd;
        }
        // Build first (buildings multiply the rent).
        if (const Offer *o = bestAffordable(state.builds, me->cash, m_reserve)) {
            cmd.type = CommandType::Build;
            cmd.args.insert(QStringLiteral("square"), o->square);
            return cmd;
        }
        // A bond is cheap and may win in the draws.
        for (const Offer &o : state.purchases) {
            if (o.kind == QLatin1StringView("bond") && me->cash - o.price >= 0) {
                cmd.type = CommandType::BuyBond;
                cmd.args.insert(QStringLiteral("bond"), o.stock);
                return cmd;
            }
        }
        // Then buy from the bank, most expensive first.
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
        // Take the deposit out when short of cash, put spare cash in otherwise.
        if (state.canWithdraw && me->cash < 2 * m_reserve) {
            cmd.type = CommandType::Withdraw;
            cmd.args.insert(QStringLiteral("amount"), me->deposit);
            return cmd;
        }
        if (state.canDeposit && me->cash > 4 * m_reserve) {
            cmd.type = CommandType::Deposit;
            cmd.args.insert(QStringLiteral("amount"), me->cash - 2 * m_reserve);
            return cmd;
        }
        cmd.type = state.phase == Phase::AwaitRoll ? CommandType::RollDice : CommandType::EndTurn;
        return cmd;
    }
    case Phase::AwaitBuyDecision: {
        const Square &sq = board.square(state.pendingSquare);
        cmd.type = me->cash - sq.price >= 0 ? CommandType::BuyProperty : CommandType::DeclineProperty;
        return cmd;
    }
    case Phase::AwaitBids:
    case Phase::AwaitChoice:
    case Phase::Lobby:
    case Phase::GameOver:
        break;
    }
    return std::nullopt;
}

} // namespace finans::ai
