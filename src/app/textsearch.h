// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QtQml/qqmlregistration.h>

class QSyntaxHighlighter;

// Incremental search in the text of a TextEdit (the rules): every match of
// `query` is marked, the current one more strongly. The case does not
// matter. When the query changes, the current match is the first one from
// where the last one began, so that typing on narrows the search in place.
class TextSearch : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QColor matchColor MEMBER m_matchColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor currentColor MEMBER m_currentColor NOTIFY colorsChanged)
    Q_PROPERTY(int count READ count NOTIFY matchesChanged)
    // The current match: its number (from 0; -1 for none) and where it is.
    Q_PROPERTY(int current READ current NOTIFY matchesChanged)
    Q_PROPERTY(int currentStart READ currentStart NOTIFY matchesChanged)
    Q_PROPERTY(int currentEnd READ currentEnd NOTIFY matchesChanged)

public:
    explicit TextSearch(QObject *parent = nullptr);
    ~TextSearch() override;

    QQuickTextDocument *document() const { return m_document; }
    void setDocument(QQuickTextDocument *document);
    QString query() const { return m_query; }
    void setQuery(const QString &query);
    int count() const { return static_cast<int>(m_matches.size()); }
    int current() const { return m_current; }
    int currentStart() const;
    int currentEnd() const;

    // Wraps around at the ends.
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void documentChanged();
    void queryChanged();
    void colorsChanged();
    void matchesChanged();

private:
    friend class SearchHighlighter;
    void refresh();
    void select(int index);

    QPointer<QQuickTextDocument> m_document;
    QSyntaxHighlighter *m_highlighter = nullptr;
    QString m_query;
    QList<int> m_matches; // where each match begins in the document
    int m_current = -1;
    int m_anchor = 0;     // the search goes on from here
    bool m_highlighting = false;
    bool m_refreshQueued = false;
    QColor m_matchColor = QColor(224, 102, 42, 90);
    QColor m_currentColor = QColor(224, 102, 42);
};
