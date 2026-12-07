#pragma once

#include "ai/aistrategy.h"
#include "ai/features.h"
#include "ai/network.h"

#include <QRandomGenerator>

#include <memory>

namespace finans::ai {

// Plays by looking one command ahead: tries every legal command on a copy
// of the game (seen as this player sees it) and takes the one after which
// the value network rates the position best. A throw of the dice is judged
// by the average over several sampled throws. With `explore` > 0 it now and
// then plays a random legal command instead (for training).
//
// Business (buying, mortgaging, banking ...) must beat throwing the dice or
// ending the turn by a small margin, a turn holds at most a few such
// commands, and a mortgage, redemption, deposit or withdrawal is never undone
// in the same turn, so that it cannot go round in circles.
//
// With a guide (the rule-based player) it plays the guide's command unless
// another looks better by a margin: the network then only has to improve on
// sound play where it is sure, and need not judge every odd line well.
class NeuralAi : public AiStrategy
{
public:
    struct Options {
        int rollSamples = 4;   // sampled throws when judging a roll
        double explore = 0.0;  // chance of a random legal command
        float margin = 0.002f; // how much better business must look than moving on
        int maxBusiness = 12;  // business commands per turn
        // With a guide (a rule-based player), play what the guide would
        // unless a command looks better by more than this margin.
        float guideMargin = 0.03f;
    };

    NeuralAi(std::shared_ptr<const ValueNetwork> network, Options options, quint32 seed,
             std::shared_ptr<AiStrategy> guide = nullptr);

    QString name() const override { return QStringLiteral("neural"); }
    std::optional<Command> decide(const GameEngine &engine, PlayerId self) override;
    // Without the engine it cannot look ahead.
    std::optional<Command> decide(const GameState &, const Board &, PlayerId) override { return std::nullopt; }

    // The network's chance that `self` wins from the position, or 1/0 when the game is over.
    float value(const GameEngine &engine, PlayerId self);

private:
    const FeatureEncoder &encoder(const GameEngine &engine);
    bool allowed(const Command &cmd) const;
    void remember(const Command &cmd);

    // What this player has done in the current turn.
    struct TurnMemory {
        int turn = -1;
        PlayerId player = NoPlayer;
        int business = 0;
        QList<int> mortgaged, redeemed;
        bool deposited = false, withdrew = false;
    };

    float judge(const GameEngine &engine, PlayerId self, const Command &cmd);

    std::shared_ptr<const ValueNetwork> m_network;
    std::shared_ptr<AiStrategy> m_guide;
    Options m_options;
    QRandomGenerator m_rng;
    std::unique_ptr<FeatureEncoder> m_encoder;
    TurnMemory m_turn;
};

} // namespace finans::ai
