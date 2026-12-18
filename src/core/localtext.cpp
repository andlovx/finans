// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "localtext.h"

#include <QFile>
#include <QJsonDocument>

namespace finans {

const QList<Language> &languages()
{
    static const QList<Language> list{
        {QStringLiteral("sv"), QStringLiteral("Svenska")},
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("da"), QStringLiteral("Dansk")},
        {QStringLiteral("de"), QStringLiteral("Deutsch")},
        {QStringLiteral("es"), QStringLiteral("Español")},
        {QStringLiteral("fr"), QStringLiteral("Français")},
        {QStringLiteral("nb"), QStringLiteral("Norsk bokmål")},
        {QStringLiteral("pt"), QStringLiteral("Português")},
        {QStringLiteral("fi"), QStringLiteral("Suomi")},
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

QString LocalText::in(QStringView language) const
{
    for (const QString &code : {language.toString(), QStringLiteral("en"), QStringLiteral("sv")}) {
        const QString text = m_texts.value(code);
        if (!text.isEmpty())
            return text;
    }
    return {};
}

namespace {

// Every language's texts file, read once.
const QHash<QString, QJsonObject> &translations()
{
    static const QHash<QString, QJsonObject> files = [] {
        QHash<QString, QJsonObject> out;
        for (const Language &l : languages()) {
            QFile f(QStringLiteral(":/finans/data/texts/%1.json").arg(l.code));
            if (!f.open(QIODevice::ReadOnly)) {
                qWarning("Cannot open %s", qPrintable(f.fileName()));
                continue;
            }
            QJsonParseError e;
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &e);
            if (e.error != QJsonParseError::NoError)
                qWarning("%s: %s", qPrintable(f.fileName()), qPrintable(e.errorString()));
            out.insert(l.code, doc.object());
        }
        return out;
    }();
    return files;
}

} // namespace

LocalText LocalText::load(const QString &section, const QString &id, const QString &field)
{
    LocalText t;
    const QHash<QString, QJsonObject> &files = translations();
    for (auto it = files.cbegin(); it != files.cend(); ++it)
        t.set(it.key(), it.value().value(section).toObject().value(id).toObject().value(field).toString());
    return t;
}

void LocalText::set(const QString &language, const QString &text)
{
    if (text.isEmpty())
        m_texts.remove(language);
    else
        m_texts.insert(language, text);
}

} // namespace finans
