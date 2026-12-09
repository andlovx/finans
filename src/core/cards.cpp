// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/cards.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace finans {

Deck::Deck(DeckType type, QList<Card> cards)
    : m_type(type)
    , m_cards(std::move(cards))
{
}

Deck Deck::fromJson(DeckType type, const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("cards: invalid JSON: %1").arg(pe.errorString());
        return Deck(type, {});
    }
    QList<Card> cards;
    const QJsonArray arr = doc.object().value(QStringLiteral("cards")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Card c;
        c.id = o.value(QStringLiteral("id")).toString();
        c.deck = type;
        c.titleSv = o.value(QStringLiteral("titleSv")).toString();
        c.titleEn = o.value(QStringLiteral("titleEn")).toString(c.titleSv);
        c.textSv = o.value(QStringLiteral("sv")).toString();
        c.textEn = o.value(QStringLiteral("en")).toString(c.textSv);
        c.effect = o.value(QStringLiteral("effect")).toObject();
        c.staysFaceUp = o.value(QStringLiteral("staysFaceUp")).toBool(false);
        c.placeholder = o.value(QStringLiteral("placeholder")).toBool(false);
        cards.append(c);
    }
    return Deck(type, cards);
}

Deck Deck::loadDefault(DeckType type, QString *error)
{
    QFile f(QStringLiteral(":/finans/data/%1.json").arg(toString(type)));
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("cards: cannot open %1").arg(f.fileName());
        return Deck(type, {});
    }
    return fromJson(type, f.readAll(), error);
}

void Deck::shuffle(QRandomGenerator &rng)
{
    for (qsizetype i = m_cards.size() - 1; i > 0; --i) {
        const auto j = static_cast<qsizetype>(rng.bounded(static_cast<quint32>(i + 1)));
        m_cards.swapItemsAt(i, j);
    }
}

std::optional<Card> Deck::draw()
{
    if (m_cards.isEmpty())
        return std::nullopt;
    Card c = m_cards.takeFirst();
    m_cards.append(c);
    return c;
}

void Deck::hold(const QString &id)
{
    for (qsizetype i = 0; i < m_cards.size(); ++i) {
        if (m_cards.at(i).id == id) {
            m_held.append(m_cards.takeAt(i));
            return;
        }
    }
}

void Deck::release(const QString &id)
{
    for (qsizetype i = 0; i < m_held.size(); ++i) {
        if (m_held.at(i).id == id) {
            m_cards.append(m_held.takeAt(i));
            return;
        }
    }
}

void Deck::moveToTop(const QString &id)
{
    for (qsizetype i = 0; i < m_cards.size(); ++i) {
        if (m_cards.at(i).id == id) {
            m_cards.move(i, 0);
            return;
        }
    }
}

const Card *Deck::find(const QString &id) const
{
    for (const QList<Card> *list : {&m_cards, &m_held}) {
        for (const Card &c : *list) {
            if (c.id == id)
                return &c;
        }
    }
    return nullptr;
}

} // namespace finans
