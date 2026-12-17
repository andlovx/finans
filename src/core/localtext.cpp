// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "localtext.h"

namespace finans {

const QList<Language> &languages()
{
    static const QList<Language> list{
        {QStringLiteral("sv"), QStringLiteral("Svenska")},
        {QStringLiteral("en"), QStringLiteral("English")},
    };
    return list;
}

bool isLanguage(QStringView code)
{
    for (const Language &l : languages()) {
        if (l.code == code)
            return true;
    }
    return false;
}

LocalText LocalText::read(const QJsonObject &object, QStringView prefix)
{
    LocalText t;
    for (const Language &l : languages()) {
        // "sv", or with a prefix "noteSv".
        QString key = prefix.toString();
        key += prefix.isEmpty() ? l.code : l.code.left(1).toUpper() + l.code.mid(1);
        const QString text = object.value(key).toString();
        if (!text.isEmpty())
            t.set(l.code, text);
    }
    return t;
}

QString LocalText::in(QStringView language) const
{
    for (const QString &code : {language.toString(), QStringLiteral("en"), QStringLiteral("sv")}) {
        const QString text = m_texts.value(code);
        if (!text.isEmpty())
            return text;
    }
    return {};
}

void LocalText::set(const QString &language, const QString &text)
{
    if (text.isEmpty())
        m_texts.remove(language);
    else
        m_texts.insert(language, text);
}

} // namespace finans
