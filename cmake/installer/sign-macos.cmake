# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Run by CPack on macOS once the files are in its staging folder, before it
# makes the disk image (CPACK_PRE_BUILD_SCRIPTS, see cmake/Packaging.cmake):
# signs Finans.app ad hoc. Apple silicon runs ARM64 code only when it is
# signed, and the install changes the app after the linker signed it
# (macdeployqt, and finans-server added into it). Ad hoc is not a developer
# signature: Gatekeeper still asks the first time.

set(apps)
foreach(root IN ITEMS "${CPACK_TEMPORARY_INSTALL_DIRECTORY}" "${CPACK_TEMPORARY_DIRECTORY}")
    if(root AND IS_DIRECTORY "${root}")
        file(GLOB found LIST_DIRECTORIES true "${root}/*.app" "${root}/*/*.app")
        list(APPEND apps ${found})
    endif()
endforeach()
list(REMOVE_DUPLICATES apps)
if(NOT apps)
    message(FATAL_ERROR "No app to sign in ${CPACK_TEMPORARY_INSTALL_DIRECTORY}")
endif()
foreach(app IN LISTS apps)
    execute_process(COMMAND codesign --force --deep --sign - "${app}" COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND codesign --verify --deep --strict --verbose "${app}" COMMAND_ERROR_IS_FATAL ANY)
    message(STATUS "Signed ad hoc: ${app}")
endforeach()
