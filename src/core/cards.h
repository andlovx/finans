// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/localtext.h"
#include "core/types.h"

#include <QJsonObject>
#include <QList>
#include <QRandomGenerator>

#include <optional>

namespace finans {

struct Card {
    QString id;
    DeckType deck = DeckType::Finanstidningen;
    LocalText title; // Finanstidningen's headlines; Börstips cards have none
    LocalText text;
    QJsonObject effect; // {"type": "cash", "amount": 500}, ...
    bool staysFaceUp = false; // Finanstidningen: applies until the next card (rule d)
    bool placeholder = false;
};

class Deck
{
public:
    Deck() = default;
    Deck(DeckType type, QList<Card> cards);

    static Deck fromJson(DeckType type, const QByteArray &json, QString *error = nullptr);
    static Deck loadDefault(DeckType type, QString *error = nullptr);

    DeckType type() const { return m_type; }
    int size() const { return static_cast<int>(m_cards.size()); }
    const QList<Card> &cards() const { return m_cards; }

    void shuffle(QRandomGenerator &rng);
    // Takes the top card and puts it at the bottom of the deck.
    std::optional<Card> draw();
    // A card a player keeps in hand leaves the deck until it is released,
    // then it goes to the bottom.
    void hold(const QString &id);
    void release(const QString &id);
    const Card *find(const QString &id) const;
    void moveToTop(const QString &id); // for tests

    // A saved game keeps the order of the deck and the cards held:
    // {"cards": [id...], "held": [id...]}. restore() takes them back, and
    // fails, leaving the deck as it was, unless they are this deck's cards.
    QJsonObject saveJson() const;
    bool restore(const QJsonObject &o);

private:
    DeckType m_type = DeckType::Finanstidningen;
    QList<Card> m_cards;
    QList<Card> m_held;
};

} // namespace finans
