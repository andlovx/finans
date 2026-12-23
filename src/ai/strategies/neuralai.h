// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aistrategy.h"
#include "ai/features.h"
#include "ai/network.h"
#include "ai/strategies/basicai.h"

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
// in the same turn, so that it cannot go round in circles. The game lends at
// any time, but a loan is only considered when a payment needs it: a debt,
// or a ticket, bond or bail chosen. Loans to buy as well made Expert weaker
// (arena, 2026-12-23).
//
// With a guide (the rule-based player) it plays the guide's command unless
// another looks better by a margin: the network then only has to improve on
// sound play where it is sure, and need not judge every odd line well.
//
// With `lookahead` > 0 (the Expert level) it then looks further over the
// dice: the few commands that rate best, and the guide's, are each played
// out that many times with random throws, everyone continuing as the
// rule-based player until this player's next turn, and the network rates
// where they end up. All commands share the same throws, so the comparison
// is fair.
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
        int lookahead = 0;            // play-outs per shortlisted command
        int shortlist = 3;            // commands played out, besides the guide's
        float lookaheadMargin = 0.01f; // the guide margin after playing out
        float window = 0.05f;         // only commands rated this close to the best are played out
    };

    NeuralAi(std::shared_ptr<const ValueNetwork> network, Options options, quint32 seed,
             std::shared_ptr<AiStrategy> guide = nullptr);

    QString name() const override { return m_options.lookahead > 0 ? QStringLiteral("expert") : QStringLiteral("neural"); }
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
    float playOut(const GameEngine &engine, PlayerId self, const Command &cmd, quint32 seed);

    std::shared_ptr<const ValueNetwork> m_network;
    std::shared_ptr<AiStrategy> m_guide;
    Options m_options;
    QRandomGenerator m_rng;
    std::unique_ptr<FeatureEncoder> m_encoder;
    TurnMemory m_turn;
    BasicAi m_rollout;
};

} // namespace finans::ai
