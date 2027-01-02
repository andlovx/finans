# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_executable(finans main.cpp)

set_source_files_properties(qml/Theme.qml qml/controls/Shades.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(finans
    URI Finans
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/pages/MenuWindow.qml
        qml/pages/NewGamePage.qml
        qml/pages/JoinGamePage.qml
        qml/pages/LobbyPage.qml
        qml/pages/SavedGamesPage.qml
        qml/pages/GameScreen.qml
        qml/board/BoardView.qml
        qml/board/BoardSquare.qml
        qml/board/BoardSurface.qml
        qml/board/Board2D.qml
        qml/board/Board3D.qml
        qml/board/DriverCab.qml
        qml/board/DriverSquareInfo.qml
        qml/board/DriverStrip.qml
        qml/board/SquareFacts.qml
        qml/board/Signpost3D.qml
        qml/board/RoomInterior.qml
        qml/board/PieceWalker.qml
        qml/board/SquareFace.qml
        qml/board/Piece2D.qml
        qml/board/MiniMap.qml
        qml/board/BoardCentre.qml
        qml/board/Building2D.qml
        qml/board/Marker3D.qml
        qml/board/Piece3D.qml
        qml/MarkerStudio.qml
        qml/board/pieces/Boat3D.qml
        qml/board/pieces/Car3D.qml
        qml/board/pieces/Plane3D.qml
        qml/board/pieces/Train3D.qml
        qml/board/pieces/BuildingMaterials.qml
        qml/board/pieces/House3D.qml
        qml/board/pieces/Shop3D.qml
        qml/board/pieces/Factory3D.qml
        qml/board/faces/BoardPrint.qml
        qml/board/faces/FacePicture.qml
        qml/board/faces/FacePriceTag.qml
        qml/board/faces/PlotFace.qml
        qml/board/faces/PlaceFace.qml
        qml/board/faces/PrisonFace.qml
        qml/board/faces/HandFace.qml
        qml/board/faces/ArrowFace.qml
        qml/board/faces/CardFace.qml
        qml/board/faces/PermitFace.qml
        qml/board/faces/BankDayFace.qml
        qml/board/faces/BankFace.qml
        qml/board/faces/StartFace.qml
        qml/board/faces/PlainFace.qml
        qml/board/art/BuildingSketch.qml
        qml/board/art/BankHall.qml
        qml/board/art/Skyline.qml
        qml/board/art/Figure.qml
        qml/board/art/BlockArrow.qml
        qml/board/art/Zigzag.qml
        qml/panel/SidePanel.qml
        qml/panel/MessagesPanel.qml
        qml/panel/StatusBar.qml
        qml/panel/DiceView.qml
        qml/panel/CompactPanel.qml
        qml/panel/BuildList.qml
        qml/popups/CardPopup.qml
        qml/popups/BondDrawPopup.qml
        qml/popups/GratuityPopup.qml
        qml/popups/NoticePopup.qml
        qml/popups/FairPlayPopup.qml
        qml/popups/SaveGameDialog.qml
        qml/popups/ChoicePopup.qml
        qml/popups/DebtPopup.qml
        qml/popups/AboutPopup.qml
        qml/popups/AuctionPopup.qml
        qml/popups/PermitBidDialog.qml
        qml/popups/BankPopup.qml
        qml/popups/BuildPopup.qml
        qml/popups/PlayerAssetsPopup.qml
        qml/popups/HelpPopup.qml
        qml/popups/RulesPopup.qml
        qml/popups/RulesText.qml
        qml/popups/RulesWindow.qml
        qml/popups/SquareInfoPopup.qml
        qml/popups/ShareInfoPopup.qml
        qml/popups/BondInfoPopup.qml
        qml/popups/DeckInfoPopup.qml
        qml/controls/FinansButton.qml
        qml/controls/PermitBadge.qml
        qml/controls/FieldBackground.qml
        qml/controls/FinansTextField.qml
        qml/controls/FinansComboBox.qml
        qml/controls/FinansComboDelegate.qml
        qml/controls/FinansSpinBox.qml
        qml/controls/FinansWindow.qml
        qml/controls/CardShadow.qml
        qml/controls/PageCard.qml
        qml/controls/SkillBadge.qml
        qml/controls/KeyMenuItem.qml
        qml/controls/PanelTab.qml
        qml/controls/Chip.qml
        qml/controls/Shade.qml
        qml/controls/Shades.qml
        qml/controls/ConfirmDialog.qml
        qml/controls/DialogBackground.qml
        qml/controls/FinansDialog.qml
        qml/controls/HeaderButton.qml
        qml/controls/CloseButton.qml
        qml/controls/SearchButton.qml
        qml/controls/FairPlayBadge.qml
    SOURCES
        gamecontroller.h gamecontroller.cpp
        gamerecords.h gamerecords.cpp
        boardlayout.h boardlayout.cpp
        extrudedgeometry.h extrudedgeometry.cpp
        trackgeometry.h trackgeometry.cpp
        roomprobe.h roomprobe.cpp
        textsearch.h textsearch.cpp
        sounds.h sounds.cpp
        screenorientation.h screenorientation.cpp
)

# Pictures of the buildings (MarkerStudio).
set(building_pictures)
foreach(building house shop factory)
    foreach(view top e s w n)
        list(APPEND building_pictures "${PROJECT_SOURCE_DIR}/resources/markers/buildings/${building}_${view}.png")
    endforeach()
endforeach()

qt_add_resources(finans "finans_assets"
    PREFIX "/finans"
    BASE "${PROJECT_SOURCE_DIR}/resources"
    FILES
        "${PROJECT_SOURCE_DIR}/resources/data/board_layout.json"
        "${PROJECT_SOURCE_DIR}/resources/icon/finans.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_blue/n.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/car_yellow/n.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_clear/n.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/train_red/n.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/boat_teal/n.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/side.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/top.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/e.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/s.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/w.png"
        "${PROJECT_SOURCE_DIR}/resources/markers/plane_orange/n.png"
        ${building_pictures}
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
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_da.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_nb.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_fi.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_de.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_es.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_fr.md"
        "${PROJECT_SOURCE_DIR}/resources/rules/rules_pt.md"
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
    TS_FILES i18n/finans_sv.ts i18n/finans_da.ts i18n/finans_nb.ts i18n/finans_fi.ts i18n/finans_de.ts i18n/finans_es.ts i18n/finans_fr.ts i18n/finans_pt.ts
    RESOURCE_PREFIX "/i18n"
)

target_link_libraries(finans PRIVATE
    finans_serverlib
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Quick3D
    Qt6::Svg
)
target_compile_definitions(finans PRIVATE FINANS_VERSION="${PROJECT_VERSION}")

# The sounds (tools/make_sounds.py), with Qt Multimedia only.
if(TARGET Qt6::Multimedia)
    target_link_libraries(finans PRIVATE Qt6::Multimedia)
    target_compile_definitions(finans PRIVATE FINANS_HAVE_SOUND)
    set(sound_files)
    foreach(sound dice turn buy build deal pay card prison free prize bankrupt fanfare)
        list(APPEND sound_files "${PROJECT_SOURCE_DIR}/resources/sounds/${sound}.wav")
    endforeach()
    qt_add_resources(finans "finans_sounds"
        PREFIX "/finans"
        BASE "${PROJECT_SOURCE_DIR}/resources"
        FILES ${sound_files}
    )
else()
    message(STATUS "Qt Multimedia not found: the game will have no sounds")
endif()

set_target_properties(finans PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER se.finans.game
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE_ICON_FILE finans.icns
)
# On macOS the app is Finans.app, as Mac apps are named, in Applications.
if(APPLE)
    set_target_properties(finans PROPERTIES OUTPUT_NAME Finans MACOSX_BUNDLE_BUNDLE_NAME Finans)
endif()

# The icon (tools/make_icon.py): in the program file on Windows, in the app
# bundle on macOS; the window takes it from the resources (main.cpp).
if(WIN32)
    target_sources(finans PRIVATE finans.rc)
elseif(APPLE)
    set(finans_icns "${PROJECT_SOURCE_DIR}/resources/icon/finans.icns")
    target_sources(finans PRIVATE "${finans_icns}")
    set_source_files_properties("${finans_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

# On Android the game is a library in an APK, which the Android build makes
# (the finans_make_apk target): none of the installing below. The app is
# se.finans.game, as on the desktop; its version code grows with the
# version (0.1.9: 109). The launcher icon is in android/res
# (tools/make_icon.py). A game hosted here is found by the others' broadcasts,
# which Android lets through only under a multicast lock (GameController).
if(ANDROID)
    math(EXPR finans_version_code
        "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
    set_target_properties(finans PROPERTIES
        QT_ANDROID_PACKAGE_NAME se.finans.game
        QT_ANDROID_APP_NAME Finans
        QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
        QT_ANDROID_VERSION_CODE ${finans_version_code}
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
    )
    qt_add_android_permission(finans NAME android.permission.CHANGE_WIFI_MULTICAST_STATE)
    return()
endif()

# The game's part of the install ("game"; the server is "server", see
# cmake/Packaging.cmake).
install(TARGETS finans
    BUNDLE DESTINATION . COMPONENT game
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT game
)
# On Linux the menu entry and its icon, in the usual places under the
# prefix (the installer adds an entry of its own, see
# cmake/installer/game.qs).
if(UNIX AND NOT APPLE)
    install(FILES se.finans.game.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT game)
    install(FILES "${PROJECT_SOURCE_DIR}/resources/icon/finans.png"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
        RENAME se.finans.game.png
        COMPONENT game)
endif()

# Bundles Qt libraries and QML imports on install (windeployqt / macdeployqt / Linux).
qt_generate_deploy_qml_app_script(
    TARGET finans
    OUTPUT_SCRIPT finans_deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    # The game's texts are in its own resources; Qt's own are not used.
    NO_TRANSLATIONS
)
install(SCRIPT ${finans_deploy_script} COMPONENT game)
