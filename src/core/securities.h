// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/localtext.h"
#include "core/types.h"

#include <QList>
#include <QString>

#include <optional>

namespace finans {

// Aktie: one certificate. Two certificates can share company and face value.
struct StockType {
    QString id;
    QString company;     // the company's id: two certificates of one company share it
    LocalText companyName;
    LocalText text;      // printed on the free share
    Money face = 0;
    int percent = 0;     // dividend percentage printed on the share
    Money dividend = 0;  // printed dividend ("Utdelning")
    std::optional<Money> buyBack; // what the bank pays ("Återköpes för")
    QList<int> squares;  // the properties the share belongs to (rule s)
    bool free = false;   // the free share ("Gratisaktie"), not needed to win
};

// Obligation: one bond, numbered 1–12 for the draws (rule t)
struct BondType {
    QString id;
    Money face = 0;
    int number = 0;
    bool free = false;   // the free bond ("Gratisobligation")
    LocalText text;      // printed on the free bond
};

struct Securities {
    QList<StockType> stocks;
    QList<BondType> bonds;

    const StockType *stock(const QString &id) const;
    const BondType *bond(const QString &id) const;
    const StockType *freeStock() const;
    const BondType *freeBond() const;

    static Securities fromJson(const QByteArray &json, QString *error = nullptr);
    static Securities loadDefault(QString *error = nullptr);
};

} // namespace finans
