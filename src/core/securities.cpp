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
        sec.stocks.append({o.value(QStringLiteral("id")).toString(),
                           o.value(QStringLiteral("company")).toString(),
                           o.value(QStringLiteral("face")).toInteger(),
                           o.value(QStringLiteral("percent")).toInt(),
                           o.value(QStringLiteral("count")).toInt()});
    }
    for (const QJsonValue &v : root.value(QStringLiteral("bonds")).toArray()) {
        const QJsonObject o = v.toObject();
        sec.bonds.append({o.value(QStringLiteral("id")).toString(),
                          o.value(QStringLiteral("face")).toInteger(),
                          o.value(QStringLiteral("count")).toInt()});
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
    return fromJson(f.readAll(), error);
}

} // namespace finans
