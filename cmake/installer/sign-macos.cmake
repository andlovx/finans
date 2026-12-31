# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Run by CPack after it made the macOS installer (CPACK_POST_BUILD_SCRIPTS,
# see cmake/Packaging.cmake): signs the installer app in the disk image ad
# hoc. Apple silicon runs ARM64 code only when it is signed, and the
# installer's data, which binarycreator adds to the app, breaks the signature
# it came with. binarycreator cannot do it itself: it takes the ad hoc
# identity "-" for an option.
#
# The image is made again as binarycreator makes it: HFS+, the volume named
# as the file, the app at the top.

foreach(dmg IN LISTS CPACK_PACKAGE_FILES)
    if(NOT dmg MATCHES "\\.dmg$")
        continue()
    endif()
    get_filename_component(volume "${dmg}" NAME_WLE)
    get_filename_component(work "${dmg}" DIRECTORY)
    set(mount "${work}/sign-mount")
    set(stage "${work}/sign-stage")
    file(REMOVE_RECURSE "${mount}" "${stage}")
    file(MAKE_DIRECTORY "${mount}" "${stage}")

    execute_process(COMMAND hdiutil attach -nobrowse -readonly -mountpoint "${mount}" "${dmg}"
        COMMAND_ERROR_IS_FATAL ANY)
    file(GLOB apps LIST_DIRECTORIES true "${mount}/*.app")
    set(copied 0)
    foreach(app IN LISTS apps)
        get_filename_component(name "${app}" NAME)
        execute_process(COMMAND ditto "${app}" "${stage}/${name}" RESULT_VARIABLE copied)
    endforeach()
    execute_process(COMMAND hdiutil detach "${mount}" COMMAND_ERROR_IS_FATAL ANY)
    if(NOT apps OR NOT copied EQUAL 0)
        message(FATAL_ERROR "No installer app to sign in ${dmg}")
    endif()

    file(GLOB apps LIST_DIRECTORIES true "${stage}/*.app")
    foreach(app IN LISTS apps)
        execute_process(COMMAND codesign --force --deep --sign - "${app}" COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND codesign --verify --deep --verbose "${app}" COMMAND_ERROR_IS_FATAL ANY)
    endforeach()

    execute_process(COMMAND hdiutil create "${dmg}" -ov -srcfolder "${stage}"
        -volname "${volume}" -fs HFS+ -format UDZO
        COMMAND_ERROR_IS_FATAL ANY)
    file(REMOVE_RECURSE "${mount}" "${stage}")
    message(STATUS "Signed ad hoc: ${dmg}")
endforeach()
