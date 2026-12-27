# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# The installer: Qt Installer Framework (IFW) through CPack, the same on
# Linux, Windows and macOS. Build the "package" preset, then run cpack in
# its build folder (docs/DEVELOPMENT.md, "Installers"). Unsigned for now.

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
set(CPACK_GENERATOR "IFW")

set(CPACK_IFW_PACKAGE_NAME "Finans")
set(CPACK_IFW_PACKAGE_TITLE "Finans")
set(CPACK_IFW_PACKAGE_PUBLISHER "The Finans contributors")
set(CPACK_IFW_PRODUCT_URL "https://github.com/")
set(CPACK_IFW_PACKAGE_START_MENU_DIRECTORY "Finans")
set(CPACK_IFW_PACKAGE_MAINTENANCE_TOOL_NAME "FinansMaintenanceTool")
set(CPACK_IFW_PACKAGE_WIZARD_STYLE "Modern")
# Linux: in the home folder, so that no root is needed. Windows: Program
# Files; macOS: Applications.
if(WIN32 OR APPLE)
    set(CPACK_IFW_TARGET_DIRECTORY "@ApplicationsDir@/Finans")
else()
    set(CPACK_IFW_TARGET_DIRECTORY "@HomeDir@/Finans")
endif()

# Where the IFW tools are: CPACK_IFW_ROOT or QTIFWDIR when given, else the
# newest QtInstallerFramework beside the Qt in use (the Qt online
# installer puts it in <Qt>/Tools).
if(NOT CPACK_IFW_ROOT AND NOT DEFINED ENV{CPACK_IFW_ROOT} AND NOT DEFINED ENV{QTIFWDIR} AND Qt6_DIR)
    file(GLOB _finans_ifw LIST_DIRECTORIES true "${Qt6_DIR}/../../../../../Tools/QtInstallerFramework/*")
    if(_finans_ifw)
        list(SORT _finans_ifw COMPARE NATURAL ORDER DESCENDING)
        list(GET _finans_ifw 0 _finans_ifw)
        get_filename_component(CPACK_IFW_ROOT "${_finans_ifw}" ABSOLUTE)
    endif()
endif()

include(CPack)
include(CPackIFW)
