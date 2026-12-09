// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/board.h"
#include "core/command.h"
#include "core/engine.h"
#include "core/state.h"

#include <optional>

namespace finans::ai {

// A pluggable decision maker for computer-controlled players. Strategies are
// pure functions of the visible game state, which keeps them easy to test,
// replace, or train offline (e.g. by self-play against the engine).
class AiStrategy
{
public:
    virtual ~AiStrategy() = default;
    virtual QString name() const = 0;
    // Called when it is `self`'s turn to act. Return the command to play,
    // or std::nullopt to do nothing.
    virtual std::optional<Command> decide(const GameState &state, const Board &board, PlayerId self) = 0;
    // The same with the whole engine at hand, for strategies that look
    // ahead on copies of the game (GameEngine::clone()). This is what the
    // AI driver calls; by default it asks the one above.
    virtual std::optional<Command> decide(const GameEngine &engine, PlayerId self)
    {
        return decide(engine.state(), engine.board(), self);
    }
};

} // namespace finans::ai
