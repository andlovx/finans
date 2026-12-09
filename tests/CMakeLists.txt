# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later

function(finans_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

finans_add_test(tst_board finans_core)
finans_add_test(tst_engine finans_core finans_ai)
finans_add_test(tst_network finans_serverlib)
