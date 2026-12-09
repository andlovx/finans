// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/types.h"

#include <QList>
#include <QString>

#include <optional>

namespace finans {

// A pair of amounts printed on a deed: without and with the building.
// std::nullopt where the deed prints a dash or leaves the field blank.
struct DeedAmounts {
    std::optional<Money> plain;
    std::optional<Money> built;
};

// A title deed ("bevis"), see resources/data/deeds.json.
struct Deed {
    QString id;
    QList<int> squares;   // one square, or 41–43 for Koncernen
    QString kind;         // residential, commercial, industrial, transport, amusement, cabin, inheritedLot, permit, group
    QString nameSv;
    QString nameEn;
    std::optional<Money> price;
    QString building;     // house, shop, factory, or empty
    Money buildCost = 0;
    std::optional<DeedAmounts> rent;
    std::optional<DeedAmounts> loan;    // nullopt: cannot be mortgaged
    std::optional<DeedAmounts> buyBack; // nullopt: not bought back
    std::optional<DeedAmounts> ticket;  // traffic places: plain = unowned, built = owned
    std::optional<DeedAmounts> entrance; // amusement places: plain = unowned, built = owned
    int addSteps = 0;       // ticket adds this to the dice
    int addOrSubtract = 0;  // ticket adds or subtracts this
    int jumpTo = 0;         // ticket jumps here
    Money inheritanceTax = 0;
    QString permit;         // "A" or "B"
    QString requiresStock;  // Koncernen: the share needed to buy it
    int shortcutTo = 0;     // Sports cabin: the owner may continue here (no gratuity)
    QString textSv;
    QString textEn;

    int square() const { return squares.isEmpty() ? 0 : squares.first(); }
};

struct Deeds {
    QList<Deed> deeds;

    // The deed for a square; Koncernen is not returned (it spans 41–43), use byId.
    const Deed *forSquare(int square) const;
    const Deed *byId(const QString &id) const;
    const Deed *ofKind(const QString &kind) const; // the first deed of a kind

    static Deeds fromJson(const QByteArray &json, QString *error = nullptr);
    static Deeds loadDefault(QString *error = nullptr);
};

} // namespace finans
