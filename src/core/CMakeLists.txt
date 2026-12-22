# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(finans_core STATIC
    types.h types.cpp
    money.h money.cpp
    localtext.h localtext.cpp
    rules.h rules.cpp
    board.h board.cpp
    cards.h cards.cpp
    securities.h securities.cpp
    deeds.h deeds.cpp
    state.h state.cpp
    command.h command.cpp
    engine.h engine.cpp
    fairplay.h fairplay.cpp
    protocol.h
)

target_include_directories(finans_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_core PUBLIC Qt6::Core)

# Game data is compiled into the core library so the server, the client and
# the tests all see the same board, cards and rules.
qt_add_resources(finans_core "finans_core_data"
    PREFIX "/finans"
    BASE "${PROJECT_SOURCE_DIR}/resources"
    FILES
        "${PROJECT_SOURCE_DIR}/resources/data/board.json"
        "${PROJECT_SOURCE_DIR}/resources/data/finanstidningen.json"
        "${PROJECT_SOURCE_DIR}/resources/data/borstips.json"
        "${PROJECT_SOURCE_DIR}/resources/data/securities.json"
        # The game data's texts, in each language.
        "${PROJECT_SOURCE_DIR}/resources/data/texts/sv.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/en.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/da.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/nb.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/fi.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/de.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/es.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/fr.json"
        "${PROJECT_SOURCE_DIR}/resources/data/texts/pt.json"
        "${PROJECT_SOURCE_DIR}/resources/data/deeds.json"
        "${PROJECT_SOURCE_DIR}/resources/data/rules.json"
)
