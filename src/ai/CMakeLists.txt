qt_add_library(finans_ai STATIC
    aistrategy.h
    levels.h levels.cpp
    features.h features.cpp
    network.h network.cpp
    aidirector.h aidirector.cpp
    # The computer players themselves, one strategy each.
    strategies/basicai.h strategies/basicai.cpp
    strategies/carelessai.h strategies/carelessai.cpp
    strategies/neuralai.h strategies/neuralai.cpp
)
target_include_directories(finans_ai PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_ai PUBLIC finans_core)

# The trained network of the Hard level (made by finans-train).
if(EXISTS "${PROJECT_SOURCE_DIR}/resources/ai/hard.json")
    qt_add_resources(finans_ai "finans_ai_networks"
        PREFIX "/finans"
        BASE "${PROJECT_SOURCE_DIR}/resources"
        FILES "${PROJECT_SOURCE_DIR}/resources/ai/hard.json"
    )
endif()
