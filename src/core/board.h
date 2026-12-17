// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/localtext.h"
#include "core/types.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace finans {

struct Square {
    int number = 0; // 1-based, as printed on the board
    SquareType type = SquareType::Blank;
    PropertyKind kind = PropertyKind::None;
    LocalText name;
    LocalText note; // what the square says besides its name, if anything
    QString group;
    Money price = 0;
    int target = 0; // MoveTo / DepositCheck
    int thenMoveTo = 0;
    MoveDirection direction = MoveDirection::Forward;
    int skipTurns = 0;
    Money threshold = 0;
    int percent = 0;
    int stockPercent = 0;
    QString permit;
    bool verified = true;

    bool isProperty() const { return type == SquareType::Property; }
};

class Board
{
public:
    Board() = default;

    static Board fromJson(const QByteArray &json, QString *error = nullptr);
    static Board loadDefault(QString *error = nullptr); // :/finans/data/board.json

    bool isValid() const { return !m_squares.isEmpty(); }
    int size() const { return static_cast<int>(m_squares.size()); }
    const QList<Square> &squares() const { return m_squares; }
    const Square &square(int number) const; // 1-based; asserts on range
    int firstOfType(SquareType type) const;  // 0 if none

    int next(int number) const;
    int previous(int number) const;

    // Squares visited when moving `steps` forward from `from` (excluding `from`).
    // With stopAtStart the walk ends early on square 1.
    QList<int> forwardPath(int from, int steps, bool stopAtStart) const;
    // Squares visited when walking from `from` to `to`.
    QList<int> pathTo(int from, int to, MoveDirection direction) const;

private:
    QList<Square> m_squares;
};

} // namespace finans
