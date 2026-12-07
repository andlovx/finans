#pragma once

#include "ai/aistrategy.h"

#include <QStringList>

#include <memory>

namespace finans::ai {

// How well a computer player plays. Easy makes careless mistakes, Normal is
// the rule-based BasicAi; Hard and Expert (a trained network) are added later.
enum class Level { Easy, Normal };

// The levels a player can choose, weakest first, as their ids ("easy", ...).
QStringList levelIds();
QString toString(Level level);
// std::nullopt for an unknown id.
std::optional<Level> levelFromString(const QString &id);
inline constexpr Level DefaultLevel = Level::Normal;

// A computer player of that level. `seed` makes its random slips repeatable.
std::shared_ptr<AiStrategy> createAi(Level level, quint32 seed);

} // namespace finans::ai
