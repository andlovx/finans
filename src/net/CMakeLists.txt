# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(finans_net STATIC
    framing.h framing.cpp
    connection.h connection.cpp
    gameclient.h gameclient.cpp
    discovery.h discovery.cpp
)
target_include_directories(finans_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_net PUBLIC finans_core Qt6::Network)
