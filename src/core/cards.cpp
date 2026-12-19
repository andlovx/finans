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
    Deck d = fromJson(type, f.readAll(), error);
    for (Card &c : d.m_cards) {
        c.title = LocalText::load(toString(type), c.id, QStringLiteral("title"));
        c.text = LocalText::load(toString(type), c.id, QStringLiteral("text"));
    }
    return d;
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

QJsonObject Deck::saveJson() const
{
    QJsonArray cards;
    for (const Card &c : m_cards)
        cards.append(c.id);
    QJsonArray held;
    for (const Card &c : m_held)
        held.append(c.id);
    return {{QStringLiteral("cards"), cards}, {QStringLiteral("held"), held}};
}

bool Deck::restore(const QJsonObject &o)
{
    QList<Card> all = m_cards + m_held;
    const auto take = [&all](const QJsonArray &ids, QList<Card> &into) {
        for (const QJsonValue &v : ids) {
            const auto it = std::find_if(all.begin(), all.end(), [&](const Card &c) { return c.id == v.toString(); });
            if (it == all.end())
                return false;
            into.append(*it);
            all.erase(it);
        }
        return true;
    };
    QList<Card> cards;
    QList<Card> held;
    if (!take(o.value(QStringLiteral("cards")).toArray(), cards) || !take(o.value(QStringLiteral("held")).toArray(), held)
        || !all.isEmpty())
        return false;
    m_cards = cards;
    m_held = held;
    return true;
}

} // namespace finans
