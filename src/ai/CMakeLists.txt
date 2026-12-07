qt_add_library(finans_ai STATIC
    aistrategy.h
    levels.h levels.cpp
    features.h features.cpp
    aidirector.h aidirector.cpp
    # The computer players themselves, one strategy each.
    strategies/basicai.h strategies/basicai.cpp
    strategies/carelessai.h strategies/carelessai.cpp
)
target_include_directories(finans_ai PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_ai PUBLIC finans_core)
