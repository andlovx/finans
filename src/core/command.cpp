// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/command.h"

#include <array>
#include <utility>

namespace finans {

namespace {
constexpr std::array<std::pair<CommandType, const char *>, 18> kCommands{{
    {CommandType::RollDice, "rollDice"},
    {CommandType::BuyProperty, "buyProperty"},
    {CommandType::DeclineProperty, "declineProperty"},
    {CommandType::EndTurn, "endTurn"},
    {CommandType::BuyStock, "buyStock"},
    {CommandType::Build, "build"},
    {CommandType::Deposit, "deposit"},
    {CommandType::Withdraw, "withdraw"},
    {CommandType::Mortgage, "mortgage"},
    {CommandType::Redeem, "redeem"},
    {CommandType::SellToBank, "sellToBank"},
    {CommandType::BuyBond, "buyBond"},
    {CommandType::PlaceBid, "placeBid"},
    {CommandType::Choose, "choose"},
    {CommandType::BidForPermit, "bidForPermit"},
    {CommandType::AuctionCard, "auctionCard"},
    {CommandType::SettleDebt, "settleDebt"},
    {CommandType::UndoPurchase, "undoPurchase"},
}};
} // namespace

QString toString(CommandType t)
{
    for (const auto &[c, name] : kCommands) {
        if (c == t)
            return QString::fromLatin1(name);
    }
    return {};
}

QJsonObject Command::toJson() const
{
    return {
        {QStringLiteral("command"), toString(type)},
        {QStringLiteral("player"), player},
        {QStringLiteral("args"), args},
    };
}

std::optional<Command> Command::fromJson(const QJsonObject &o)
{
    const QString name = o.value(QStringLiteral("command")).toString();
    for (const auto &[c, n] : kCommands) {
        if (name == QLatin1StringView(n)) {
            Command cmd;
            cmd.type = c;
            cmd.player = o.value(QStringLiteral("player")).toInt(NoPlayer);
            cmd.args = o.value(QStringLiteral("args")).toObject();
            return cmd;
        }
    }
    return std::nullopt;
}

} // namespace finans
