// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "textsearch.h"

#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextDocument>

// Marks the matches, over the text's own formatting.
class SearchHighlighter : public QSyntaxHighlighter
{
public:
    SearchHighlighter(TextSearch *search, QTextDocument *document)
        : QSyntaxHighlighter(document)
        , m_search(search)
    {
    }

protected:
    void highlightBlock(const QString &text) override
    {
        const QString &query = m_search->m_query;
        if (query.isEmpty())
            return;
        const int base = currentBlock().position();
        for (int i = text.indexOf(query, 0, Qt::CaseInsensitive); i >= 0;
             i = text.indexOf(query, i + query.size(), Qt::CaseInsensitive)) {
            QTextCharFormat format;
            const bool current = base + i == m_search->currentStart();
            format.setBackground(current ? m_search->m_currentColor : m_search->m_matchColor);
            // White on the marks, also in the rules' coloured headings.
            format.setForeground(Qt::white);
            setFormat(i, static_cast<int>(query.size()), format);
        }
    }

private:
    TextSearch *m_search;
};

TextSearch::TextSearch(QObject *parent)
    : QObject(parent)
{
    connect(this, &TextSearch::colorsChanged, this, [this] { select(m_current); });
}

TextSearch::~TextSearch() = default;

void TextSearch::setDocument(QQuickTextDocument *document)
{
    if (m_document == document)
        return;
    delete m_highlighter;
    m_highlighter = nullptr;
    m_document = document;
    if (document && document->textDocument()) {
        QTextDocument *doc = document->textDocument();
        m_highlighter = new SearchHighlighter(this, doc);
        // New text (the language changed): search it again, once it is all
        // in. Marking the matches changes the document too: not that.
        connect(doc, &QTextDocument::contentsChanged, m_highlighter, [this] {
            if (m_highlighting || m_refreshQueued)
                return;
            m_refreshQueued = true;
            QMetaObject::invokeMethod(this, [this] {
                m_refreshQueued = false;
                refresh();
            }, Qt::QueuedConnection);
        });
    }
    emit documentChanged();
    refresh();
}

void TextSearch::setQuery(const QString &query)
{
    if (m_query == query)
        return;
    m_query = query;
    emit queryChanged();
    refresh();
}

int TextSearch::currentStart() const
{
    return m_current >= 0 ? m_matches.at(m_current) : -1;
}

int TextSearch::currentEnd() const
{
    return m_current >= 0 ? m_matches.at(m_current) + static_cast<int>(m_query.size()) : -1;
}

void TextSearch::refresh()
{
    m_matches.clear();
    QTextDocument *doc = m_document ? m_document->textDocument() : nullptr;
    if (doc && !m_query.isEmpty()) {
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            const QString text = b.text();
            for (int i = text.indexOf(m_query, 0, Qt::CaseInsensitive); i >= 0;
                 i = text.indexOf(m_query, i + m_query.size(), Qt::CaseInsensitive))
                m_matches.append(b.position() + i);
        }
    }
    // The first match from where the search was.
    int index = m_matches.isEmpty() ? -1 : 0;
    for (int i = 0; i < m_matches.size(); ++i) {
        if (m_matches.at(i) >= m_anchor) {
            index = i;
            break;
        }
    }
    m_current = -1;
    select(index);
}

void TextSearch::next()
{
    if (!m_matches.isEmpty())
        select((m_current + 1) % m_matches.size());
}

void TextSearch::previous()
{
    if (!m_matches.isEmpty())
        select((m_current - 1 + m_matches.size()) % m_matches.size());
}

void TextSearch::select(int index)
{
    m_current = index;
    if (index >= 0)
        m_anchor = m_matches.at(index);
    if (m_highlighter) {
        m_highlighting = true;
        m_highlighter->rehighlight();
        m_highlighting = false;
    }
    emit matchesChanged();
}
