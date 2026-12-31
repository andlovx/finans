# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# The installer: Qt Installer Framework (IFW) through CPack on Linux and
# Windows; on macOS a disk image to drag Finans.app from into Applications,
# as Mac apps come. Build the "package" preset, then run cpack in its build
# folder (docs/DEVELOPMENT.md, "Installers"). Unsigned for now.

set(CPACK_PACKAGE_NAME "Finans")
set(CPACK_PACKAGE_VENDOR "The Finans contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Finans")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
if(WIN32)
    set(_finans_system "windows")
elseif(APPLE)
    set(_finans_system "macos")
else()
    set(_finans_system "linux")
endif()
set(CPACK_PACKAGE_FILE_NAME "Finans-${PROJECT_VERSION}-${_finans_system}")
if(APPLE)
    # Finans.app, with finans-server inside it, beside a link to
    # Applications. All of it in the one image: no components to choose.
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_DMG_VOLUME_NAME "Finans")
    set(CPACK_MONOLITHIC_INSTALL ON)
    # No licence to accept before the image opens, as Mac apps come (and
    # hdiutil attach in the release workflow would wait for it). The
    # installers' licence page is CPACK_RESOURCE_FILE_LICENSE above, which
    # the minimum CMake version would otherwise put on the image too.
    set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE OFF)
    # The app signed ad hoc before it goes into the image
    # (installer/sign-macos.cmake): Apple silicon runs ARM64 code only when
    # it is signed. Not a developer signature: Gatekeeper still asks.
    set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_LIST_DIR}/installer/sign-macos.cmake")
else()
    set(CPACK_GENERATOR "IFW")
endif()

set(CPACK_IFW_PACKAGE_NAME "Finans")
set(CPACK_IFW_PACKAGE_TITLE "Finans")
set(CPACK_IFW_PACKAGE_PUBLISHER "The Finans contributors")
set(CPACK_IFW_PRODUCT_URL "https://github.com/andlovx/finans")
set(CPACK_IFW_PACKAGE_MAINTENANCE_TOOL_NAME "FinansMaintenanceTool")
set(CPACK_IFW_PACKAGE_WIZARD_STYLE "Modern")
# The icon (tools/make_icon.py): of the installer and the maintenance tool,
# and of its window.
if(WIN32)
    set(CPACK_IFW_PACKAGE_ICON "${PROJECT_SOURCE_DIR}/resources/icon/finans.ico")
endif()
set(CPACK_IFW_PACKAGE_WINDOW_ICON "${PROJECT_SOURCE_DIR}/resources/icon/finans.png")
# The look: the game's dark dialogs (installer/style.qss) and our pictures
# (tools/make_installer_art.py), the watermark down the left of every page in
# place of IFW's list of pages, the banner behind the page titles. The
# wizard's size is the one the pictures are made for.
set(CPACK_IFW_PACKAGE_STYLE_SHEET "${CMAKE_CURRENT_LIST_DIR}/installer/style.qss")
set(CPACK_IFW_PACKAGE_TITLE_COLOR "#eeeadc")
set(CPACK_IFW_PACKAGE_WATERMARK "${CMAKE_CURRENT_LIST_DIR}/installer/watermark.png")
set(CPACK_IFW_PACKAGE_BANNER "${CMAKE_CURRENT_LIST_DIR}/installer/banner.png")
set(CPACK_IFW_PACKAGE_WIZARD_SHOW_PAGE_LIST OFF)
set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_WIDTH 820)
set(CPACK_IFW_PACKAGE_WIZARD_DEFAULT_HEIGHT 580)
# The welcome on the first page (installer/control.qs).
set(CPACK_IFW_PACKAGE_CONTROL_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/installer/control.qs")
# "Start Finans now" on the last page.
if(WIN32)
    set(CPACK_IFW_PACKAGE_RUN_PROGRAM "@TargetDir@/bin/finans.exe")
else()
    set(CPACK_IFW_PACKAGE_RUN_PROGRAM "@TargetDir@/bin/finans")
endif()
set(CPACK_IFW_PACKAGE_RUN_PROGRAM_DESCRIPTION "Start Finans now")
# Only the game and the server: nothing else is installed.
set(CPACK_COMPONENTS_ALL game server)
# Only for the one installing, by default; the game's script
# (installer/game.qs) changes it with the choice of all users or only them.
if(WIN32)
    set(CPACK_IFW_TARGET_DIRECTORY "@HomeDir@/AppData/Local/Programs/Finans")
else()
    set(CPACK_IFW_TARGET_DIRECTORY "@HomeDir@/Finans")
endif()

# Where the IFW tools are: CPACK_IFW_ROOT or QTIFWDIR when given, else the
# newest QtInstallerFramework beside the Qt in use (the Qt online
# installer puts it in <Qt>/Tools). Only there: CPackIFW would look in PATH
# first, where another IFW may be (install-qt-action puts one there).
if(NOT CPACK_IFW_ROOT)
    if(DEFINED ENV{CPACK_IFW_ROOT})
        set(CPACK_IFW_ROOT "$ENV{CPACK_IFW_ROOT}")
    elseif(DEFINED ENV{QTIFWDIR})
        set(CPACK_IFW_ROOT "$ENV{QTIFWDIR}")
    elseif(Qt6_DIR)
        file(GLOB _finans_ifw LIST_DIRECTORIES true "${Qt6_DIR}/../../../../../Tools/QtInstallerFramework/*")
        if(_finans_ifw)
            list(SORT _finans_ifw COMPARE NATURAL ORDER DESCENDING)
            list(GET _finans_ifw 0 _finans_ifw)
            get_filename_component(CPACK_IFW_ROOT "${_finans_ifw}" ABSOLUTE)
        endif()
    endif()
endif()
if(CPACK_IFW_ROOT)
    foreach(_finans_tool binarycreator repogen installerbase devtool archivegen)
        string(TOUPPER "${_finans_tool}" _finans_var)
        find_program(CPACK_IFW_${_finans_var}_EXECUTABLE ${_finans_tool}
            PATHS "${CPACK_IFW_ROOT}/bin" NO_DEFAULT_PATH)
    endforeach()
endif()

include(CPack)
if(APPLE)
    return()
endif()
include(CPackIFW)

# The game, always; the server for LAN games (finans-server), if chosen. The
# server uses the game's Qt.
cpack_add_component(game
    DISPLAY_NAME "Finans"
    DESCRIPTION "The game"
    REQUIRED)
cpack_add_component(server
    DISPLAY_NAME "LAN server"
    DESCRIPTION "finans-server: a game server without a window, for games on the local network"
    DISABLED
    DEPENDS game)
cpack_ifw_configure_component(game
    DISPLAY_NAME "Finans" sv "Finans"
    DESCRIPTION "The game" sv "Spelet"
    SCRIPT "${CMAKE_CURRENT_LIST_DIR}/installer/game.qs"
    USER_INTERFACES "${CMAKE_CURRENT_LIST_DIR}/installer/scope.ui"
    LICENSES "GPL-3.0-or-later" "${PROJECT_SOURCE_DIR}/LICENSE"
    SORTING_PRIORITY 2)
cpack_ifw_configure_component(server
    DISPLAY_NAME "LAN server" sv "LAN-server"
    DESCRIPTION "finans-server: a game server without a window, for games on the local network"
                sv "finans-server: en spelserver utan fönster, för spel i det lokala nätverket"
    SORTING_PRIORITY 1)
