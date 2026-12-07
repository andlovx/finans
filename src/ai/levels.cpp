#include "ai/levels.h"

#include "ai/features.h"
#include "ai/strategies/basicai.h"
#include "ai/strategies/carelessai.h"
#include "ai/strategies/neuralai.h"

#include <QMutex>

namespace finans::ai {

namespace {
struct Entry {
    Level level;
    const char *id;
};
constexpr Entry Levels[] = {{Level::Easy, "easy"}, {Level::Normal, "normal"}, {Level::Hard, "hard"}};

QMutex networkMutex;
std::shared_ptr<const ValueNetwork> hardNetwork;
bool hardLoaded = false;

// The bundled network, if it fits the features of the bundled game data.
std::shared_ptr<const ValueNetwork> loadBundled()
{
    QString error;
    auto network = ValueNetwork::load(QStringLiteral(":/finans/ai/hard.json"), &error);
    if (!network)
        return nullptr;
    auto engine = GameEngine::createDefault(Rules(), 1);
    if (!engine || network->inputs() != FeatureEncoder(*engine).size()) {
        qWarning("The Hard network does not fit the game data; Hard is not available");
        return nullptr;
    }
    return std::make_shared<const ValueNetwork>(std::move(*network));
}

bool available(Level level)
{
    return level != Level::Hard || levelNetwork(Level::Hard) != nullptr;
}
} // namespace

std::shared_ptr<const ValueNetwork> levelNetwork(Level level)
{
    if (level != Level::Hard)
        return nullptr;
    QMutexLocker lock(&networkMutex);
    if (!hardLoaded) {
        hardNetwork = loadBundled();
        hardLoaded = true;
    }
    return hardNetwork;
}

void setLevelNetwork(Level level, std::shared_ptr<const ValueNetwork> network)
{
    if (level != Level::Hard)
        return;
    QMutexLocker lock(&networkMutex);
    hardNetwork = std::move(network);
    hardLoaded = hardNetwork != nullptr;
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
            return std::make_shared<NeuralAi>(network, NeuralAi::Options{}, seed, std::make_shared<BasicAi>());
        break;
    case Level::Normal:
        break;
    }
    return std::make_shared<BasicAi>();
}

} // namespace finans::ai
