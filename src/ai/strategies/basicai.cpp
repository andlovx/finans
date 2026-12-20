// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/strategies/basicai.h"

#include "core/rules.h"
#include "core/securities.h"

#include <QJsonArray>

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
        // Too little cash for a ticket, a bond or bail: borrow, when the
        // engine's suggestion is loans alone (rule b); nothing is sold for them.
        const auto canBorrow = [&](Money cost) {
            if (me->cash >= cost || c.plan.isEmpty())
                return false;
            Money raised = 0;
            for (const Offer &o : c.plan) {
                if (o.kind != QLatin1StringView("mortgage"))
                    return false;
                raised += o.price;
            }
            return me->cash + raised >= cost;
        };
        const auto affordable = [&](Money cost) { return me->cash - cost >= m_reserve || canBorrow(cost); };
        QString option;
        if (c.kind == QLatin1StringView("sellTicket"))
            option = QStringLiteral("sell");
        else if (c.kind == QLatin1StringView("buyTicket"))
            option = pick("buy", "refuse", affordable(price));
        else if (c.kind == QLatin1StringView("sellPermit")) // a site permit, for a good price
            option = pick("sell", "refuse", price >= 3000);
        else if (c.kind == QLatin1StringView("buyBond") || c.kind == QLatin1StringView("pickBond")
                 || c.kind == QLatin1StringView("drawBond")) {
            // A bond by number: the one that wins the most on average, in
            // the draw about to be held or else in the small draw (rule t).
            // Bought if the reserve allows; the auction's winner has paid.
            QList<Money> prizes;
            for (const QJsonValue &v : c.data.value(QStringLiteral("prizes")).toArray())
                prizes.append(v.toInteger());
            if (prizes.isEmpty())
                prizes = Rules().smallDrawPrizes;
            const QString best = c.bestBond(prizes);
            const bool take = c.kind == QLatin1StringView("pickBond") || affordable(price);
            option = take && !best.isEmpty() ? best : QStringLiteral("skip");
        } else if (c.kind == QLatin1StringView("bail"))
            option = pick("pay", "prison", affordable(c.data.value(QStringLiteral("bail")).toInteger()));
        else if (c.kind == QLatin1StringView("harbourStep"))
            option = QStringLiteral("plus");
        else if (c.kind == QLatin1StringView("moveDirection"))
            option = QStringLiteral("forward");
        else if (c.kind == QLatin1StringView("joinCartel"))
            option = QStringLiteral("join"); // against the leader
        else if (c.kind == QLatin1StringView("cabinShortcut"))
            option = QStringLiteral("stay");
        else if (c.kind == QLatin1StringView("freeSteps")) {
            // The most steps, but not onto a square that sends the piece
            // back (from square 1, 10 steps lead to 11 and back to 1).
            option = c.options.isEmpty() ? QString() : c.options.last();
            for (qsizetype i = c.options.size() - 1; i >= 0; --i) {
                const QList<int> path = board.forwardPath(me->position, c.options.at(i).toInt(), true);
                const Square &to = board.square(path.isEmpty() ? me->position : path.last());
                if (to.type != SquareType::MoveTo || to.direction != MoveDirection::Back) {
                    option = c.options.at(i);
                    break;
                }
            }
        } else
            option = c.options.isEmpty() ? QString() : c.options.last(); // ownPlot: any
        cmd.type = CommandType::Choose;
        cmd.args.insert(QStringLiteral("option"), option);
        if (me->cash < c.cost(option))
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
        // A bond is cheap and may win in the draws: the number that wins
        // the most on average in the small draw.
        static const Securities securities = Securities::loadDefault();
        const Offer *bond = nullptr;
        double bondValue = -1;
        for (const Offer &o : state.purchases) {
            const BondType *bt = securities.bond(o.stock);
            if (o.kind != QLatin1StringView("bond") || me->cash - o.price < 0 || !bt)
                continue;
            if (const double v = expectedBondPrize(bt->number, Rules().smallDrawPrizes); v > bondValue) {
                bondValue = v;
                bond = &o;
            }
        }
        if (bond) {
            cmd.type = CommandType::BuyBond;
            cmd.args.insert(QStringLiteral("bond"), bond->stock);
            return cmd;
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
