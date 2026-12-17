// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringView>

namespace finans {

// A language the game can be played in: its code (as in the data files and
// the translation files) and its name in itself, as shown in the menus.
struct Language {
    QString code; // "sv", "en", ...
    QString name; // "Svenska", "English", ...
};

// The game's languages: Swedish (the original game's) and English first,
// then the others.
const QList<Language> &languages();
bool isLanguage(QStringView code);

// A text from the game's data in each of its languages: a square's name, a
// card's text. Each language has its texts in a file of its own,
// resources/data/texts/<code>.json; sv.json is the original's.
class LocalText
{
public:
    LocalText() = default;

    // The text from every language's file: in each, under `section`
    // ("squares", "deeds", "finanstidningen", "borstips", "companies",
    // "shares", "bonds"), then the square's
    // number or the id, then `field` ("name", "note", "title", "text").
    static LocalText load(const QString &section, const QString &id, const QString &field);

    // The text in `language`; where it has none, the English text, and else
    // the Swedish one.
    QString in(QStringView language) const;
    bool has(QStringView language) const { return !m_texts.value(language.toString()).isEmpty(); }
    bool isEmpty() const { return m_texts.isEmpty(); }

    void set(const QString &language, const QString &text);

private:
    QHash<QString, QString> m_texts;
};

} // namespace finans
