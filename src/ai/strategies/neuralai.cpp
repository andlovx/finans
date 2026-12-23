// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/strategies/neuralai.h"

#include <QJsonArray>

#include <algorithm>

namespace finans::ai {

NeuralAi::NeuralAi(std::shared_ptr<const ValueNetwork> network, Options options, quint32 seed,
                   std::shared_ptr<AiStrategy> guide)
    : m_network(std::move(network))
    , m_guide(std::move(guide))
    , m_options(options)
    , m_rng(seed)
{
}

const FeatureEncoder &NeuralAi::encoder(const GameEngine &engine)
{
    // The layout depends only on the game data, the same in every game.
    if (!m_encoder)
        m_encoder = std::make_unique<FeatureEncoder>(engine);
    return *m_encoder;
}

float NeuralAi::value(const GameEngine &engine, PlayerId self)
{
    const GameState &s = engine.state();
    if (s.phase == Phase::GameOver)
        return s.winner == self ? 1.0f : 0.0f;
    const Player *p = s.findPlayer(self);
    if (!p || p->bankrupt)
        return 0.0f;
    return m_network->evaluate(encoder(engine).encode(engine, self));
}

namespace {

bool isBusiness(CommandType t)
{
    switch (t) {
    case CommandType::BuyStock:
    case CommandType::Build:
    case CommandType::Deposit:
    case CommandType::Withdraw:
    case CommandType::Mortgage:
    case CommandType::Redeem:
    case CommandType::SellToBank:
    case CommandType::BuyBond:
        return true;
    case CommandType::BuyProperty:
        // Buying the plot stood on is a yes/no decision; buying from the
        // offers in AwaitRoll/AwaitEndTurn (with a square) is business.
        return false;
    default:
        return false;
    }
}

bool isMoveOn(CommandType t)
{
    return t == CommandType::RollDice || t == CommandType::EndTurn;
}

int squareOf(const Command &c)
{
    return c.args.value(QStringLiteral("square")).toInt();
}

// The network sees how many bonds a player has, not their numbers: which
// bond is decided here, the one that wins the most on average in the draw
// about to be held, or else in the small draw (rule t). Commands for the
// other bonds are dropped.
void keepBestBond(QList<Command> &legal, const GameEngine &engine)
{
    const GameState &s = engine.state();
    const QList<Money> &small = engine.rules().smallDrawPrizes;
    if (s.phase == Phase::AwaitChoice && !s.choices.isEmpty()) {
        const Choice &c = s.choices.first();
        const QJsonObject numbers = c.data.value(QStringLiteral("numbers")).toObject();
        if (numbers.isEmpty())
            return;
        QList<Money> prizes;
        for (const QJsonValue &v : c.data.value(QStringLiteral("prizes")).toArray())
            prizes.append(v.toInteger());
        const QString best = c.bestBond(prizes.isEmpty() ? small : prizes);
        legal.removeIf([&](const Command &cmd) {
            const QString option = cmd.args.value(QStringLiteral("option")).toString();
            return cmd.type == CommandType::Choose && numbers.contains(option) && option != best;
        });
        return;
    }
    QString best;
    double bestValue = -1;
    for (const Command &cmd : std::as_const(legal)) {
        if (cmd.type != CommandType::BuyBond)
            continue;
        const QString id = cmd.args.value(QStringLiteral("bond")).toString();
        if (const BondType *bt = engine.securities().bond(id)) {
            if (const double v = expectedBondPrize(bt->number, small); v > bestValue) {
                bestValue = v;
                best = id;
            }
        }
    }
    legal.removeIf([&](const Command &cmd) {
        return cmd.type == CommandType::BuyBond && cmd.args.value(QStringLiteral("bond")).toString() != best;
    });
}

// The player whose cash pays: the director for a cartel member.
const Player *payer(const GameState &s, PlayerId self)
{
    if (s.cartel.has(self))
        return s.findPlayer(s.cartel.director);
    return s.findPlayer(self);
}

bool samePurse(const GameState &s, PlayerId a, PlayerId b)
{
    return a == b || (s.cartel.has(a) && s.cartel.has(b));
}

// Whether a payment needs a loan: a debt, or a choice that costs more than
// the cash.
bool loanNeeded(const GameState &s, PlayerId self)
{
    const Player *p = payer(s, self);
    if (!p)
        return false;
    for (const Debt &d : s.debts) {
        if (samePurse(s, d.player, self))
            return true;
    }
    if (s.phase == Phase::AwaitChoice && !s.choices.isEmpty()) {
        const Choice &c = s.choices.first();
        if (!samePurse(s, c.player, self))
            return false;
        Money cost = 0;
        for (const QString &option : c.options)
            cost = qMax(cost, c.cost(option));
        return p->cash < cost;
    }
    return false;
}

} // namespace

bool NeuralAi::allowed(const Command &cmd) const
{
    const bool business = isBusiness(cmd.type)
        || (cmd.type == CommandType::BuyProperty && cmd.args.contains(QStringLiteral("square")));
    if (!business)
        return true;
    if (m_turn.business >= m_options.maxBusiness)
        return false;
    switch (cmd.type) {
    case CommandType::Mortgage:
        return !m_turn.redeemed.contains(squareOf(cmd));
    case CommandType::Redeem:
        return !m_turn.mortgaged.contains(squareOf(cmd));
    case CommandType::Deposit:
        return !m_turn.withdrew;
    case CommandType::Withdraw:
        return !m_turn.deposited;
    default:
        return true;
    }
}

void NeuralAi::remember(const Command &cmd)
{
    if (isBusiness(cmd.type) || (cmd.type == CommandType::BuyProperty && cmd.args.contains(QStringLiteral("square"))))
        ++m_turn.business;
    switch (cmd.type) {
    case CommandType::Mortgage: m_turn.mortgaged.append(squareOf(cmd)); break;
    case CommandType::Redeem: m_turn.redeemed.append(squareOf(cmd)); break;
    case CommandType::Deposit: m_turn.deposited = true; break;
    case CommandType::Withdraw: m_turn.withdrew = true; break;
    default: break;
    }
}

// The value after `cmd`, averaged over a few throws for a roll; -1 when refused.
float NeuralAi::judge(const GameEngine &engine, PlayerId self, const Command &cmd)
{
    const int samples = cmd.type == CommandType::RollDice ? std::max(1, m_options.rollSamples) : 1;
    float total = 0;
    int counted = 0;
    for (int k = 0; k < samples; ++k) {
        auto copy = engine.clone(m_rng.generate(), self);
        if (!copy->apply(cmd).ok)
            return -1;
        total += value(*copy, self);
        ++counted;
    }
    return total / static_cast<float>(counted);
}

std::optional<Command> NeuralAi::decide(const GameEngine &engine, PlayerId self)
{
    const GameState &s = engine.state();
    if (m_turn.turn != s.turn || m_turn.player != self) {
        m_turn = TurnMemory{};
        m_turn.turn = s.turn;
        m_turn.player = self;
    }

    QList<Command> legal = engine.legalCommands(self);
    legal.removeIf([this](const Command &c) { return !allowed(c); });
    if (!loanNeeded(s, self))
        legal.removeIf([](const Command &c) { return c.type == CommandType::Mortgage; });
    keepBestBond(legal, engine);
    if (legal.isEmpty())
        return std::nullopt;
    const auto chosen = [this](const Command &c) {
        remember(c);
        return c;
    };
    if (legal.size() == 1)
        return chosen(legal.constFirst());
    if (m_options.explore > 0 && m_rng.generateDouble() < m_options.explore)
        return chosen(legal.at(static_cast<qsizetype>(m_rng.bounded(static_cast<quint32>(legal.size())))));

    struct Scored {
        Command cmd;
        float value; // with the preference for moving on
    };
    QList<Scored> scored;
    for (const Command &cmd : std::as_const(legal)) {
        float v = judge(engine, self, cmd);
        if (v < 0)
            continue;
        // Moving on wins unless business is clearly better.
        if (isMoveOn(cmd.type))
            v += m_options.margin;
        scored.append({cmd, v});
    }
    if (scored.isEmpty())
        return chosen(legal.constFirst());
    std::stable_sort(scored.begin(), scored.end(), [](const Scored &a, const Scored &b) { return a.value > b.value; });

    std::optional<Command> guided;
    float guidedValue = -1;
    if (m_guide) {
        if (const auto g = m_guide->decide(s, engine.board(), self)) {
            const float v = judge(engine, self, *g);
            if (v >= 0) {
                guided = g;
                guidedValue = v + (isMoveOn(g->type) ? m_options.margin : 0);
            }
        }
    }

    if (m_options.lookahead > 0) {
        // The shortlist: the best few, and the guide's command first.
        QList<Command> shortlist;
        const auto same = [](const Command &a, const Command &b) { return a.type == b.type && a.args == b.args; };
        if (guided)
            shortlist.append(*guided);
        const float top = std::max(scored.constFirst().value, guidedValue);
        for (const Scored &c : std::as_const(scored)) {
            if (shortlist.size() >= m_options.shortlist + (guided ? 1 : 0) || c.value < top - m_options.window)
                break;
            if (std::none_of(shortlist.cbegin(), shortlist.cend(), [&](const Command &x) { return same(x, c.cmd); }))
                shortlist.append(c.cmd);
        }
        if (shortlist.size() == 1)
            return chosen(shortlist.constFirst());
        std::vector<quint32> seeds(static_cast<std::size_t>(m_options.lookahead));
        for (quint32 &seed : seeds)
            seed = m_rng.generate();
        int best = -1;
        float bestValue = -1;
        float guideValue = -1;
        for (int i = 0; i < shortlist.size(); ++i) {
            const Command &cmd = shortlist.at(i);
            float total = 0;
            for (quint32 seed : seeds)
                total += std::max(0.0f, playOut(engine, self, cmd, seed));
            float v = total / static_cast<float>(seeds.size());
            if (isMoveOn(cmd.type))
                v += m_options.margin;
            if (guided && i == 0)
                guideValue = v;
            if (best < 0 || v > bestValue) {
                bestValue = v;
                best = i;
            }
        }
        if (guided && bestValue <= guideValue + m_options.lookaheadMargin)
            return chosen(*guided);
        return chosen(shortlist.at(best));
    }

    if (guided && scored.constFirst().value <= guidedValue + m_options.guideMargin)
        return chosen(*guided);
    return chosen(scored.constFirst().cmd);
}

// Plays `cmd` and then the game on, everyone as the rule-based player, until
// it is this player's turn to throw again; the value there. -1 when refused.
float NeuralAi::playOut(const GameEngine &engine, PlayerId self, const Command &cmd, quint32 seed)
{
    auto copy = engine.clone(seed, self);
    if (!copy->apply(cmd).ok)
        return -1;
    const int startTurn = engine.state().turn;
    for (int step = 0; step < 400; ++step) {
        const GameState &s = copy->state();
        if (s.phase == Phase::GameOver || s.players[static_cast<std::size_t>(self)].bankrupt)
            break;
        if (s.turn > startTurn && s.phase == Phase::AwaitRoll && s.currentPlayerId() == self)
            break;
        const PlayerId id = s.actor();
        const auto next = m_rollout.decide(s, copy->board(), id);
        if (!next || !copy->apply(*next).ok)
            break;
    }
    return value(*copy, self);
}

} // namespace finans::ai
