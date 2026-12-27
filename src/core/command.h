// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/types.h"

#include <QJsonObject>

#include <optional>

namespace finans {

// BuyProperty: args.square, or the square on offer (Sports cabin).
// BuyStock: args.stock, a share id. Build: args.square.
// Deposit, Withdraw: args.amount. Mortgage, Redeem: args.square.
// SellToBank: args.square or args.stock. BuyBond: args.bond.
// BidForPermit: args.permit ("A" or "B"), args.seller (its owner), args.price;
// sent by any player, the owner is asked (choice sellPermit). AuctionCard: args.card, a kept card
// that may be sold to the highest bidder (the Börstips "Fängelsefri").
// PlaceBid: args.amount, 0 to pass; sent by any bidder, not only the current player.
// Choose: args.option, one of the options of the first pending choice; sent by
// the player that choice belongs to. With args.raise true an option the player
// cannot pay for from cash first takes the loans and sales in the choice's
// plan (rule b).
// SettleDebt: no args; a player in debt takes the loans and sales the engine
// suggests (GameState::debts).
// UndoPurchase: args.square, args.stock or args.bond, one of this turn's bank
// purchases (GameState::undoable): the bank takes it back for what it cost.
enum class CommandType {
    RollDice, BuyProperty, DeclineProperty, EndTurn, BuyStock, Build,
    Deposit, Withdraw, Mortgage, Redeem, SellToBank, BuyBond, PlaceBid, Choose,
    BidForPermit, AuctionCard, SettleDebt, UndoPurchase,
};

QString toString(CommandType t);

// An intent sent by a player (human client or AI) to the authoritative engine.
struct Command {
    CommandType type = CommandType::EndTurn;
    PlayerId player = NoPlayer;
    QJsonObject args;

    QJsonObject toJson() const;
    static std::optional<Command> fromJson(const QJsonObject &o);
};

} // namespace finans
