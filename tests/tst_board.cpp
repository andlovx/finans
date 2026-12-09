// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/board.h"
#include "core/cards.h"
#include "core/deeds.h"
#include "core/securities.h"
#include "core/money.h"

#include <QSet>
#include <QTest>

using namespace finans;

class TestBoard : public QObject
{
    Q_OBJECT

private slots:
    void loadsDefaultBoard()
    {
        QString error;
        const Board b = Board::loadDefault(&error);
        QVERIFY2(b.isValid(), qPrintable(error));
        QCOMPARE(b.size(), 60);
        QVERIFY(b.square(1).type == SquareType::Start);
        QCOMPARE(b.square(43).price, Money(15000));
    }

    void forwardPathWrapsAndStopsAtStart()
    {
        const Board b = Board::loadDefault();
        QCOMPARE(b.forwardPath(58, 5, false), (QList<int>{59, 60, 1, 2, 3}));
        QCOMPARE(b.forwardPath(58, 5, true), (QList<int>{59, 60, 1}));
    }

    void pathToBackwards()
    {
        const Board b = Board::loadDefault();
        QCOMPARE(b.pathTo(34, 31, MoveDirection::Back), (QList<int>{33, 32, 31}));
        QCOMPARE(b.pathTo(45, 2, MoveDirection::Jump), (QList<int>{2}));
    }

    // The component counts printed in the rule sheet's contents list.
    void componentsMatchRuleSheet()
    {
        QString error;
        const Deeds deeds = Deeds::loadDefault(&error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(deeds.deeds.size(), 28);

        const Securities sec = Securities::loadDefault(&error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(sec.stocks.size(), 16);
        QSet<QString> ids;
        for (const StockType &st : sec.stocks) {
            ids.insert(st.id);
            QCOMPARE(st.dividend, st.face * st.percent / 100);
        }
        QCOMPARE(ids.size(), 16);
        QCOMPARE(sec.bonds.size(), 12);
        QVERIFY(sec.freeStock());
        QCOMPARE(sec.freeBond()->number, 1);

        const Deck ft = Deck::loadDefault(DeckType::Finanstidningen, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(ft.size(), 12);
        const Deck bt = Deck::loadDefault(DeckType::Borstips, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(bt.size(), 20);
        for (const Card &c : ft.cards() + bt.cards())
            QVERIFY2(!c.placeholder && !c.textEn.isEmpty() && !c.textSv.isEmpty(), qPrintable(c.id));
    }

    // Every plot on the board has a deed with the same price.
    void deedsMatchBoard()
    {
        const Board b = Board::loadDefault();
        const Deeds deeds = Deeds::loadDefault();
        for (int n = 1; n <= b.size(); ++n) {
            const Square &sq = b.square(n);
            if (sq.type != SquareType::Property)
                continue;
            const Deed *d = deeds.forSquare(n);
            QVERIFY2(d, qPrintable(QStringLiteral("no deed for square %1").arg(n)));
            QCOMPARE(d->price.value_or(0), sq.price);
            QCOMPARE(d->nameSv, sq.nameSv);
        }
        QCOMPARE(deeds.forSquare(6)->kind, QStringLiteral("inheritedLot"));
        QCOMPARE(deeds.forSquare(20)->permit, QStringLiteral("A"));
        const Deed *group = deeds.byId(QStringLiteral("koncernen"));
        QCOMPARE(group->squares, (QList<int>{41, 42, 43}));
        QCOMPARE(Securities::loadDefault().stock(group->requiresStock)->face, Money(100000));
        // Mortgage values: houses can be mortgaged, shops cannot (rule n).
        QCOMPARE(deeds.forSquare(8)->loan->built.value_or(0), Money(4000));
        QVERIFY(!deeds.forSquare(17)->loan->built);
        QVERIFY(!deeds.forSquare(41)->loan);
    }

    void denominatesMoney()
    {
        Money rest = 0;
        const auto notes = denominate(13750, &rest);
        QCOMPARE(notes, (QList<QPair<int, int>>{{10000, 1}, {2000, 1}, {1000, 1}, {500, 1}, {200, 1}, {50, 1}}));
        QCOMPARE(rest, Money(0));
    }
};

QTEST_GUILESS_MAIN(TestBoard)
#include "tst_board.moc"
