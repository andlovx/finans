# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.21)

project(Finans
    VERSION 0.2.0
    DESCRIPTION "Finans - a classic Swedish board game about plots, stocks and bonds"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(FINANS_BUILD_CLIENT "Build the QML game client" ON)
option(FINANS_BUILD_SERVER "Build the headless game server" ON)
option(FINANS_BUILD_TESTS  "Build unit tests" ON)

set(_finans_qt_components Core Network)
if(FINANS_BUILD_CLIENT)
    list(APPEND _finans_qt_components Gui Qml Quick QuickControls2 Quick3D Svg LinguistTools)
endif()
if(FINANS_BUILD_TESTS)
    list(APPEND _finans_qt_components Test)
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS ${_finans_qt_components})
if(FINANS_BUILD_CLIENT)
    # Sounds play only with Qt Multimedia; without it the game is silent.
    find_package(Qt6 6.12 QUIET OPTIONAL_COMPONENTS Multimedia)
endif()
qt_standard_project_setup(REQUIRES 6.12)
include(GNUInstallDirs)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_subdirectory(src/core)
add_subdirectory(src/net)
add_subdirectory(src/ai)
add_subdirectory(src/server)
add_subdirectory(src/arena)
add_subdirectory(src/train)
if(FINANS_BUILD_CLIENT)
    add_subdirectory(src/app)
    # The installers; on Android the APK instead (src/app).
    if(NOT ANDROID)
        include(cmake/Packaging.cmake)
    endif()
endif()

if(FINANS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
