// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/engine.h"

#include <vector>

namespace finans::ai {

// Turns a position into a fixed-length list of numbers for a neural network,
// seen from one player ("self"). The players are numbered relative to self in
// turn order: slot 0 is self, slot 1 plays next, and so on; slots for absent
// seats are zero. Money is in units of 100 000 kr. The layout:
//   game:    phase (one-hot), self acts now, self's turn, turn number,
//            players left, the face-up headline (one-hot or none),
//            buildings left per type, bond on offer, cartel formed
//   players: per slot: present, bankrupt, cash, deposit, position (one-hot),
//            laps, turns to skip, in prison, permits A and B, vehicle
//            (one-hot by traffic place), cards in hand, bail, bill, bill due,
//            off to prison, shares held per share, bonds held, cartel
//            member, cartel director
//   squares: per ownable square: owner slot (one-hot, or none), built,
//            mortgaged, entrance money waiting
// The layout depends only on the game data, not on the position, so every
// position of a game encodes to the same length.
class FeatureEncoder
{
public:
    static constexpr int Slots = 6; // the most players a game can have

    explicit FeatureEncoder(const GameEngine &engine);

    int size() const { return m_size; }
    std::vector<float> encode(const GameEngine &engine, PlayerId self) const;

private:
    QList<int> m_squares;     // ownable squares (plots, places, the inherited plot)
    QStringList m_stocks;     // share ids
    QStringList m_headlines;  // Finanstidningen cards that stay face up
    QStringList m_vehicles;   // traffic places with tickets
    QStringList m_buildings;  // house, shop, factory
    int m_boardSize = 0;
    int m_playerSize = 0;
    int m_size = 0;
};

} // namespace finans::ai
