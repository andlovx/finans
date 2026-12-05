#pragma once

#include "core/types.h"

#include <QJsonObject>

namespace finans {

struct Rules {
    int diceCount = 2;          // the original uses one or two dice
    int minPlayers = 2;
    int maxPlayers = 6;         // six markers in the box
    Money startCash = 30000;    // TODO: from the rule book
    bool stopAtStart = true;    // "Stanna på ruta 1" - a lap always ends on square 1
    bool lapBeforeCards = true; // "Spelare skall gå ett varv innan han får taga ett kort första gången"
    int rentPercent = 10;       // placeholder rent when a square has no explicit rent
    int maxMoveChain = 8;       // guards against endless "move to" chains

    QJsonObject toJson() const;
    static Rules fromJson(const QJsonObject &o);
    static Rules loadDefault(); // :/finans/data/rules.json
};

} // namespace finans
