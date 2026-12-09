// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aistrategy.h"
#include "ai/network.h"

#include <QStringList>

#include <memory>

namespace finans::ai {

// How well a computer player plays. Easy makes careless mistakes, Normal is
// the rule-based BasicAi, Hard looks one command ahead with a trained value
// network (resources/ai/hard.json, made by finans-train), Expert also plays
// its best few commands out over the dice (resources/ai/expert.json, else
// Hard's network).
enum class Level { Easy, Normal, Hard, Expert };

// The levels a player can choose now, weakest first, as their ids ("easy",
// ...). Hard and Expert are only there when a network has been loaded.
QStringList levelIds();
QString toString(Level level);
// std::nullopt for an unknown id or a level that is not available.
std::optional<Level> levelFromString(const QString &id);
inline constexpr Level DefaultLevel = Level::Normal;

// The network Hard or Expert plays with: the bundled one unless another was set.
std::shared_ptr<const ValueNetwork> levelNetwork(Level level);
// Plays Hard or Expert with this network instead (finans-arena, finans-train, tests);
// nullptr goes back to the bundled one.
void setLevelNetwork(Level level, std::shared_ptr<const ValueNetwork> network);

// A computer player of that level. `seed` makes its random choices repeatable.
std::shared_ptr<AiStrategy> createAi(Level level, quint32 seed);

} // namespace finans::ai
