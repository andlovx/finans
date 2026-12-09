// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/money.h"

#include <QLocale>

namespace finans {

QList<int> banknoteDenominations()
{
    return {10000, 2000, 1000, 500, 200, 50};
}

QList<QPair<int, int>> denominate(Money amount, Money *remainder)
{
    QList<QPair<int, int>> result;
    Money left = amount < 0 ? 0 : amount;
    for (int note : banknoteDenominations()) {
        const auto count = static_cast<int>(left / note);
        if (count > 0) {
            result.append({note, count});
            left -= static_cast<Money>(count) * note;
        }
    }
    if (remainder)
        *remainder = left;
    return result;
}

QString formatMoney(Money amount)
{
    // Swedish grouping uses a (non-breaking) space regardless of UI language.
    static const QLocale sv(QLocale::Swedish, QLocale::Sweden);
    return sv.toString(amount) + QStringLiteral(" kr");
}

} // namespace finans
