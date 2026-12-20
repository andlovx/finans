// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/securities.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace finans {

const StockType *Securities::stock(const QString &id) const
{
    for (const StockType &s : stocks) {
        if (s.id == id)
            return &s;
    }
    return nullptr;
}

const BondType *Securities::bond(const QString &id) const
{
    for (const BondType &b : bonds) {
        if (b.id == id)
            return &b;
    }
    return nullptr;
}

const StockType *Securities::freeStock() const
{
    for (const StockType &s : stocks) {
        if (s.free)
            return &s;
    }
    return nullptr;
}

const BondType *Securities::freeBond() const
{
    for (const BondType &b : bonds) {
        if (b.free)
            return &b;
    }
    return nullptr;
}

Securities Securities::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("securities: invalid JSON: %1").arg(pe.errorString());
        return {};
    }
    Securities sec;
    const QJsonObject root = doc.object();
    for (const QJsonValue &v : root.value(QStringLiteral("stocks")).toArray()) {
        const QJsonObject o = v.toObject();
        StockType st;
        st.id = o.value(QStringLiteral("id")).toString();
        st.company = o.value(QStringLiteral("company")).toString();
        st.face = o.value(QStringLiteral("face")).toInteger();
        st.percent = o.value(QStringLiteral("percent")).toInt();
        st.dividend = o.value(QStringLiteral("dividend")).toInteger(st.face * st.percent / 100);
        if (const QJsonValue b = o.value(QStringLiteral("buyBack")); b.isDouble())
            st.buyBack = b.toInteger();
        for (const QJsonValue &s : o.value(QStringLiteral("squares")).toArray())
            st.squares.append(s.toInt());
        st.free = o.value(QStringLiteral("free")).toBool(false);
        sec.stocks.append(st);
    }
    for (const QJsonValue &v : root.value(QStringLiteral("bonds")).toArray()) {
        const QJsonObject o = v.toObject();
        BondType bt;
        bt.id = o.value(QStringLiteral("id")).toString();
        bt.face = o.value(QStringLiteral("face")).toInteger();
        bt.number = o.value(QStringLiteral("number")).toInt();
        bt.free = o.value(QStringLiteral("free")).toBool(false);
        sec.bonds.append(bt);
    }
    return sec;
}

Securities Securities::loadDefault(QString *error)
{
    QFile f(QStringLiteral(":/finans/data/securities.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("securities: cannot open %1").arg(f.fileName());
        return {};
    }
    Securities sec = fromJson(f.readAll(), error);
    for (StockType &st : sec.stocks) {
        st.companyName = LocalText::load(QStringLiteral("companies"), st.company, QStringLiteral("name"));
        st.text = LocalText::load(QStringLiteral("shares"), st.id, QStringLiteral("text"));
    }
    for (BondType &bt : sec.bonds)
        bt.text = LocalText::load(QStringLiteral("bonds"), bt.id, QStringLiteral("text"));
    return sec;
}

double expectedBondPrize(int number, const QList<Money> &prizes)
{
    // As GameEngine::runBondDraw: with equal dice the lowest prize goes to
    // the number below (two 1s: number 12).
    double total = 0;
    for (int a = 1; a <= 6; ++a) {
        for (int b = 1; b <= 6; ++b) {
            const int low = a != b ? qMin(a, b) : a == 1 ? 12 : a - 1;
            const int numbers[] = {a + b, qMax(a, b), low};
            for (int i = 0; i < 3 && i < prizes.size(); ++i) {
                if (numbers[i] == number)
                    total += static_cast<double>(prizes.at(i));
            }
        }
    }
    return total / 36;
}

} // namespace finans
