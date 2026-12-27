# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(finans_serverlib STATIC
    gameserver.h gameserver.cpp
)
target_include_directories(finans_serverlib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_serverlib PUBLIC finans_core finans_net finans_ai Qt6::Network)

if(FINANS_BUILD_SERVER)
    qt_add_executable(finans-server main.cpp)
    target_link_libraries(finans-server PRIVATE finans_serverlib)
    target_compile_definitions(finans-server PRIVATE FINANS_VERSION="${PROJECT_VERSION}")
    # The "server" part of the install (cmake/Packaging.cmake). On macOS
    # beside the game in its app bundle, which has the Qt it needs.
    if(APPLE AND FINANS_BUILD_CLIENT)
        # macdeployqt only sets up the game, so tell the server itself where
        # the bundle's Qt frameworks are.
        set_property(TARGET finans-server APPEND PROPERTY INSTALL_RPATH "@executable_path/../Frameworks")
        install(TARGETS finans-server RUNTIME DESTINATION finans.app/Contents/MacOS COMPONENT server)
    else()
        install(TARGETS finans-server RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT server)
    endif()
endif()
