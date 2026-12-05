#include "core/board.h"
#include "core/money.h"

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
