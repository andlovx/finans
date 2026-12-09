# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Trains the value network of the Hard computer level by self-play.
qt_add_executable(finans-train main.cpp)
target_link_libraries(finans-train PRIVATE finans_ai finans_core)
