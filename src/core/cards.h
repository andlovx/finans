#pragma once

#include "core/types.h"

#include <QJsonObject>
#include <QList>
#include <QRandomGenerator>

#include <optional>

namespace finans {

struct Card {
    QString id;
    DeckType deck = DeckType::Finanstidningen;
    QString titleSv;
    QString titleEn;
    QString textSv;
    QString textEn;
    QJsonObject effect; // {"type": "cash", "amount": 500}, ...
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

private:
    DeckType m_type = DeckType::Finanstidningen;
    QList<Card> m_cards;
};

} // namespace finans
