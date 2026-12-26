// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/levels.h"

#include "ai/features.h"
#include "ai/strategies/basicai.h"
#include "ai/strategies/carelessai.h"
#include "ai/strategies/neuralai.h"

#include <QFile>
#include <QMutex>

namespace finans::ai {

namespace {
struct Entry {
    Level level;
    const char *id;
};
constexpr Entry Levels[] = {{Level::Easy, "easy"}, {Level::Normal, "normal"}, {Level::Hard, "hard"}, {Level::Expert, "expert"}};

QMutex networkMutex;
// The networks of Hard and Expert, loaded when first asked for.
struct Networks {
    std::shared_ptr<const ValueNetwork> hard, expert;
    bool hardLoaded = false, expertLoaded = false;
} networks;

// A bundled network, if there is one and it fits the features of the game data.
std::shared_ptr<const ValueNetwork> loadBundled(const QString &name)
{
    const QString path = QStringLiteral(":/finans/ai/%1.json").arg(name);
    if (!QFile::exists(path))
        return nullptr;
    QString error;
    auto network = ValueNetwork::load(path, &error);
    if (!network) {
        qWarning("%s: %s", qPrintable(path), qPrintable(error));
        return nullptr;
    }
    auto engine = GameEngine::createDefault(Rules(), 1);
    if (!engine || network->inputs() != FeatureEncoder(*engine).size()) {
        qWarning("%s does not fit the game data", qPrintable(path));
        return nullptr;
    }
    return std::make_shared<const ValueNetwork>(std::move(*network));
}

bool available(Level level)
{
    return (level != Level::Hard && level != Level::Expert) || levelNetwork(level) != nullptr;
}
} // namespace

std::shared_ptr<const ValueNetwork> levelNetwork(Level level)
{
    if (level != Level::Hard && level != Level::Expert)
        return nullptr;
    QMutexLocker lock(&networkMutex);
    if (!networks.hardLoaded) {
        networks.hard = loadBundled(QStringLiteral("hard"));
        networks.hardLoaded = true;
    }
    if (level == Level::Hard)
        return networks.hard;
    if (!networks.expertLoaded) {
        networks.expert = loadBundled(QStringLiteral("expert"));
        networks.expertLoaded = true;
    }
    // Expert looks further ahead with Hard's network when it has none of its own.
    return networks.expert ? networks.expert : networks.hard;
}

void setLevelNetwork(Level level, std::shared_ptr<const ValueNetwork> network)
{
    QMutexLocker lock(&networkMutex);
    if (level == Level::Hard) {
        networks.hard = std::move(network);
        networks.hardLoaded = networks.hard != nullptr;
    } else if (level == Level::Expert) {
        networks.expert = std::move(network);
        networks.expertLoaded = networks.expert != nullptr;
    }
}

QStringList levelIds()
{
    QStringList ids;
    for (const Entry &e : Levels) {
        if (available(e.level))
            ids.append(QString::fromLatin1(e.id));
    }
    return ids;
}

QString toString(Level level)
{
    for (const Entry &e : Levels) {
        if (e.level == level)
            return QString::fromLatin1(e.id);
    }
    return {};
}

std::optional<Level> levelFromString(const QString &id)
{
    for (const Entry &e : Levels) {
        if (id == QLatin1StringView(e.id) && available(e.level))
            return e.level;
    }
    return std::nullopt;
}

std::shared_ptr<AiStrategy> createAi(Level level, quint32 seed)
{
    switch (level) {
    case Level::Easy:
        return std::make_shared<CarelessAi>(std::make_shared<BasicAi>(), 0.35, seed);
    case Level::Hard:
        // The network improves on the rule-based player's moves.
        if (auto network = levelNetwork(Level::Hard))
            return std::make_shared<NeuralAi>(network, NeuralAi::Options{}, seed, std::make_shared<BasicAi>(3000, 0.6));
        break;
    case Level::Expert:
        if (auto network = levelNetwork(Level::Expert)) {
            NeuralAi::Options o;
            o.lookahead = 8;
            return std::make_shared<NeuralAi>(network, o, seed, std::make_shared<BasicAi>(3000, 0.7));
        }
        break;
    case Level::Normal:
        break;
    }
    return std::make_shared<BasicAi>();
}

} // namespace finans::ai
