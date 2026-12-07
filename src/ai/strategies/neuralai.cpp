#include "ai/strategies/neuralai.h"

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

    int best = -1;
    float bestValue = -1;
    for (int i = 0; i < legal.size(); ++i) {
        const Command &cmd = legal.at(i);
        float v = judge(engine, self, cmd);
        if (v < 0)
            continue;
        // Moving on wins unless business is clearly better.
        if (isMoveOn(cmd.type))
            v += m_options.margin;
        if (best < 0 || v > bestValue) {
            bestValue = v;
            best = i;
        }
    }
    if (m_guide) {
        if (const auto g = m_guide->decide(s, engine.board(), self)) {
            const float v = judge(engine, self, *g);
            if (v >= 0 && (best < 0 || bestValue <= v + m_options.guideMargin + (isMoveOn(g->type) ? m_options.margin : 0)))
                return chosen(*g);
        }
    }
    return chosen(legal.at(std::max(best, 0)));
}

} // namespace finans::ai
