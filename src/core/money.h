// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/types.h"

#include <QList>
#include <QPair>

namespace finans {

// Paper money denominations of the original game, in kr.
QList<int> banknoteDenominations();

// Splits an amount into banknotes (largest first). Returns (denomination, count) pairs
// for non-zero counts. Any remainder that is not a multiple of the smallest note is
// returned through `remainder`.
QList<QPair<int, int>> denominate(Money amount, Money *remainder = nullptr);

// "12 500 kr"
QString formatMoney(Money amount);

} // namespace finans
