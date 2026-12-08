qt_add_executable(finans main.cpp)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(finans
    URI Finans
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/MainMenu.qml
        qml/NewGamePage.qml
        qml/JoinGamePage.qml
        qml/LobbyPage.qml
        qml/GameScreen.qml
        qml/BoardView.qml
        qml/BoardSquare.qml
        qml/SquareFace.qml
        qml/BuildingSketch.qml
        qml/BlockArrow.qml
        qml/Zigzag.qml
        qml/Skyline.qml
        qml/Figure.qml
        qml/BankHall.qml
        qml/PlayerMarker.qml
        qml/DiceView.qml
        qml/SidePanel.qml
        qml/MessagesPanel.qml
        qml/CardPopup.qml
        qml/MiniMap.qml
        qml/FinansButton.qml
        qml/PlayerAssetsPopup.qml
        qml/RulesPopup.qml
        qml/BankPopup.qml
        qml/AuctionPopup.qml
        qml/ChoicePopup.qml
        qml/SkillBadge.qml
    SOURCES
        gamecontroller.h gamecontroller.cpp
        boardlayout.h boardlayout.cpp
)

qt_add_resources(finans "finans_assets"
    PREFIX "/finans"
    BASE "${PROJECT_SOURCE_DIR}/resources"
    FILES
        "${PROJECT_SOURCE_DIR}/resources/data/board_layout.json"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue.svg"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow.svg"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear.svg"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red.svg"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal.svg"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange.svg"
        "${PROJECT_SOURCE_DIR}/resources/buildings/house_green.svg"
        "${PROJECT_SOURCE_DIR}/resources/buildings/house_red.svg"
        "${PROJECT_SOURCE_DIR}/resources/buildings/house_black.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/go.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/prison.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/inherited.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/taxi.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/station.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/airport.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/cinema.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/tivoli.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/racecourse.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/harbour.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/cabin.svg"
        "${PROJECT_SOURCE_DIR}/resources/pictures/hand.svg"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_sv.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_en.md"
        "${PROJECT_SOURCE_DIR}/resources/fonts/IBMPlexSansCondensed-Bold.ttf"
        "${PROJECT_SOURCE_DIR}/resources/fonts/IBMPlexSansCondensed-SemiBold.ttf"
)

# qt_add_qml_module adds a finans_tooling target that holds copies of the QML files in
# the build folder. Leave it out of lupdate, or the .ts file lists every QML string
# twice, once with a path into build/.
if(TARGET finans_tooling)
    set_property(TARGET finans_tooling PROPERTY QT_EXCLUDE_FROM_TRANSLATION ON)
endif()

qt_add_translations(finans
    TS_FILES i18n/finans_sv.ts
    RESOURCE_PREFIX "/i18n"
)

target_link_libraries(finans PRIVATE
    finans_serverlib
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)
target_compile_definitions(finans PRIVATE FINANS_VERSION="${PROJECT_VERSION}")

set_target_properties(finans PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER se.finans.game
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
)

install(TARGETS finans
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Bundles Qt libraries and QML imports on install (windeployqt / macdeployqt / Linux).
qt_generate_deploy_qml_app_script(
    TARGET finans
    OUTPUT_SCRIPT finans_deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${finans_deploy_script})
