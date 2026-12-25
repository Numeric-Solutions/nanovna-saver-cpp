# NanoVNA-Saver Qt 6 / C++ port
# Copyright (C) 2019, 2020 Rune B. Broberg
# Copyright (C) 2020ff NanoVNA-Saver Authors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_executable(test_golden_loader
    test_golden_loader.cpp
)
target_link_libraries(test_golden_loader
    PRIVATE
        nanovna_core
        Qt6::Test
)
target_compile_definitions(test_golden_loader
    PRIVATE
        NANOVNA_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
)
nanovna_set_warnings(test_golden_loader)

add_test(NAME test_golden_loader COMMAND test_golden_loader)
set_tests_properties(test_golden_loader PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
