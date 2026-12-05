#pragma once

#include "core/types.h"

#include <QList>
#include <QString>

namespace finans {

// Aktie
struct StockType {
    QString id;
    QString company;
    Money face = 0;
    int percent = 0; // dividend percentage printed on the share
    int count = 0;   // number of certificates in the box
};

// Obligation
struct BondType {
    QString id;
    Money face = 0;
    int count = 0;
};

struct Securities {
    QList<StockType> stocks;
    QList<BondType> bonds;

    const StockType *stock(const QString &id) const;
    const BondType *bond(const QString &id) const;

    static Securities fromJson(const QByteArray &json, QString *error = nullptr);
    static Securities loadDefault(QString *error = nullptr);
};

} // namespace finans
