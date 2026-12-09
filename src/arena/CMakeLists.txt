# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Plays computer players against each other and reports how often each wins.
qt_add_executable(finans-arena main.cpp)
target_link_libraries(finans-arena PRIVATE finans_ai finans_core)
