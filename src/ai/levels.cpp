#include "ai/levels.h"

#include "ai/strategies/basicai.h"
#include "ai/strategies/carelessai.h"

namespace finans::ai {

namespace {
struct Entry {
    Level level;
    const char *id;
};
constexpr Entry Levels[] = {{Level::Easy, "easy"}, {Level::Normal, "normal"}};
} // namespace

QStringList levelIds()
{
    QStringList ids;
    for (const Entry &e : Levels)
        ids.append(QString::fromLatin1(e.id));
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
        if (id == QLatin1StringView(e.id))
            return e.level;
    }
    return std::nullopt;
}

std::shared_ptr<AiStrategy> createAi(Level level, quint32 seed)
{
    switch (level) {
    case Level::Easy:
        return std::make_shared<CarelessAi>(std::make_shared<BasicAi>(), 0.35, seed);
    case Level::Normal:
        break;
    }
    return std::make_shared<BasicAi>();
}

} // namespace finans::ai
