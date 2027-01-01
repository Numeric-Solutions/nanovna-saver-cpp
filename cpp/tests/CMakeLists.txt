# NanoVNA-Saver Qt 6 / C++ port
# Copyright (C) 2019, 2020 Rune B. Broberg
# Copyright (C) 2020ff NanoVNA-Saver Authors
# SPDX-License-Identifier: GPL-3.0-or-later

function(nanovna_add_test target)
    qt_add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            nanovna_core
            Qt6::Test
    )
    target_include_directories(${target}
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_compile_definitions(${target}
        PRIVATE
            NANOVNA_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
            NANOVNA_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/../tests/data"
    )
    nanovna_set_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

nanovna_add_test(test_golden_loader test_golden_loader.cpp)
nanovna_add_test(test_rftools test_rftools.cpp)
nanovna_add_test(test_sitools test_sitools.cpp)
nanovna_add_test(test_touchstone test_touchstone.cpp)
nanovna_add_test(test_calibration test_calibration.cpp)
nanovna_add_test(test_tdr test_tdr.cpp)
nanovna_add_test(test_analysis test_analysis.cpp)
nanovna_add_test(test_export test_export.cpp)
if(NANOVNA_IGOR_H5XP_ACTIVE)
    if(TARGET HDF5::HDF5)
        target_link_libraries(test_export PRIVATE HDF5::HDF5)
    else()
        target_include_directories(test_export SYSTEM PRIVATE ${HDF5_INCLUDE_DIRS})
        target_link_libraries(test_export PRIVATE ${HDF5_C_LIBRARIES})
    endif()
    target_compile_definitions(test_export PRIVATE NANOVNA_ENABLE_IGOR_H5XP=1)
endif()

function(nanovna_add_hardware_test target)
    qt_add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            nanovna_hardware
            Qt6::Test
    )
    target_include_directories(${target}
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_compile_definitions(${target}
        PRIVATE
            NANOVNA_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/../tests/data"
    )
    nanovna_set_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )
endfunction()

nanovna_add_hardware_test(test_vna_v1 test_vna_v1.cpp)
nanovna_add_hardware_test(test_vna_v2 test_vna_v2.cpp)
nanovna_add_hardware_test(test_sweep_worker test_sweep_worker.cpp)

function(nanovna_add_chart_test target)
    qt_add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            nanovna_chart_math
            Qt6::Test
            Qt6::Gui
    )
    target_include_directories(${target}
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )
    nanovna_set_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

nanovna_add_chart_test(test_chart_math test_chart_math.cpp)
nanovna_add_chart_test(test_smith_geometry test_smith_geometry.cpp)
nanovna_add_chart_test(test_trace_style test_trace_style.cpp)
nanovna_add_chart_test(test_overlay_math test_overlay_math.cpp)
nanovna_add_chart_test(test_axis_settings test_axis_settings.cpp)
nanovna_add_chart_test(test_trace_hit test_trace_hit.cpp)

function(nanovna_add_session_test target)
    qt_add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            nanovna_session
            Qt6::Test
    )
    target_include_directories(${target}
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${CMAKE_SOURCE_DIR}/src
    )
    target_compile_definitions(${target}
        PRIVATE
            NANOVNA_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/../tests/data"
    )
    nanovna_set_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )
endfunction()

nanovna_add_session_test(test_vna_controller test_vna_controller.cpp)
nanovna_add_session_test(test_ui_models test_ui_models.cpp)
nanovna_add_session_test(test_marker_style test_marker_style.cpp)

qt_add_executable(test_marker_panel test_marker_panel.cpp)
target_link_libraries(test_marker_panel
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_marker_panel
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_marker_panel)
add_test(NAME test_marker_panel COMMAND test_marker_panel)
set_tests_properties(test_marker_panel PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_ui_polish test_ui_polish.cpp)
target_link_libraries(test_ui_polish
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_ui_polish
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_ui_polish)
add_test(NAME test_ui_polish COMMAND test_ui_polish)
set_tests_properties(test_ui_polish PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_hover_markers test_hover_markers.cpp)
target_link_libraries(test_hover_markers
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_hover_markers
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_hover_markers)
add_test(NAME test_hover_markers COMMAND test_hover_markers)
set_tests_properties(test_hover_markers PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_popout_trace_style test_popout_trace_style.cpp)
target_link_libraries(test_popout_trace_style
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_popout_trace_style
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_popout_trace_style)
add_test(NAME test_popout_trace_style COMMAND test_popout_trace_style)
set_tests_properties(test_popout_trace_style PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_axis_dialog test_axis_dialog.cpp)
target_link_libraries(test_axis_dialog
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_axis_dialog
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_axis_dialog)
add_test(NAME test_axis_dialog COMMAND test_axis_dialog)
set_tests_properties(test_axis_dialog PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_overlay_ui test_overlay_ui.cpp)
target_link_libraries(test_overlay_ui
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_overlay_ui
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_overlay_ui)
add_test(NAME test_overlay_ui COMMAND test_overlay_ui)
set_tests_properties(test_overlay_ui PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_serial_model test_serial_model.cpp)
target_link_libraries(test_serial_model
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_serial_model
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_serial_model)
add_test(NAME test_serial_model COMMAND test_serial_model)
set_tests_properties(test_serial_model PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_marker_drag test_marker_drag.cpp)
target_link_libraries(test_marker_drag
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_marker_drag
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_marker_drag)
add_test(NAME test_marker_drag COMMAND test_marker_drag)
set_tests_properties(test_marker_drag PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_color_picker_preview test_color_picker_preview.cpp)
target_link_libraries(test_color_picker_preview
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_color_picker_preview
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_color_picker_preview)
add_test(NAME test_color_picker_preview COMMAND test_color_picker_preview)
set_tests_properties(test_color_picker_preview PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_trace_context_menu test_trace_context_menu.cpp)
target_link_libraries(test_trace_context_menu
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_trace_context_menu
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_trace_context_menu)
add_test(NAME test_trace_context_menu COMMAND test_trace_context_menu)
set_tests_properties(test_trace_context_menu PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_match_line_color test_match_line_color.cpp)
target_link_libraries(test_match_line_color
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_match_line_color
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_match_line_color)
add_test(NAME test_match_line_color COMMAND test_match_line_color)
set_tests_properties(test_match_line_color PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_dual_y_units test_dual_y_units.cpp)
target_link_libraries(test_dual_y_units
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dual_y_units
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dual_y_units)
add_test(NAME test_dual_y_units COMMAND test_dual_y_units)
set_tests_properties(test_dual_y_units PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

if(UNIX)
    add_test(NAME test_build_script_syntax
             COMMAND bash -n ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/build.sh)
    add_test(NAME test_build_script_help
             COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/build.sh --help)
    add_test(NAME test_build_script_qt_prefix_rejects_flag
             COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/build.sh --qt-prefix --debug)
    set_tests_properties(test_build_script_qt_prefix_rejects_flag PROPERTIES WILL_FAIL TRUE)
    add_test(NAME test_build_script_qt_prefix_missing
             COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/build.sh --qt-prefix /no/such/qt-prefix --no-test)
    set_tests_properties(test_build_script_qt_prefix_missing PROPERTIES WILL_FAIL TRUE)
endif()

qt_add_executable(test_sweep_panel test_sweep_panel.cpp)
target_link_libraries(test_sweep_panel
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_sweep_panel
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_sweep_panel)
add_test(NAME test_sweep_panel COMMAND test_sweep_panel)
set_tests_properties(test_sweep_panel PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_menu_tooltips test_menu_tooltips.cpp)
target_link_libraries(test_menu_tooltips
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_menu_tooltips
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_menu_tooltips)
add_test(NAME test_menu_tooltips COMMAND test_menu_tooltips)
set_tests_properties(test_menu_tooltips PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

qt_add_executable(test_dialog_trace_style test_dialog_trace_style.cpp)
target_link_libraries(test_dialog_trace_style
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_trace_style
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_trace_style)
add_test(NAME test_dialog_trace_style COMMAND test_dialog_trace_style)
set_tests_properties(test_dialog_trace_style PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 120
)

qt_add_executable(test_dialog_axis_settings test_dialog_axis_settings.cpp)
target_link_libraries(test_dialog_axis_settings
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_axis_settings
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_axis_settings)
add_test(NAME test_dialog_axis_settings COMMAND test_dialog_axis_settings)
set_tests_properties(test_dialog_axis_settings PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_dialog_marker_style test_dialog_marker_style.cpp)
target_link_libraries(test_dialog_marker_style
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_marker_style
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_marker_style)
add_test(NAME test_dialog_marker_style COMMAND test_dialog_marker_style)
set_tests_properties(test_dialog_marker_style PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_dialog_calibration test_dialog_calibration.cpp)
target_link_libraries(test_dialog_calibration
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_calibration
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_calibration)
add_test(NAME test_dialog_calibration COMMAND test_dialog_calibration)
set_tests_properties(test_dialog_calibration PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_dialog_display_settings test_dialog_display_settings.cpp)
target_link_libraries(test_dialog_display_settings
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_display_settings
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_display_settings)
add_test(NAME test_dialog_display_settings COMMAND test_dialog_display_settings)
set_tests_properties(test_dialog_display_settings PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_dialog_analysis_about test_dialog_analysis_about.cpp)
target_link_libraries(test_dialog_analysis_about
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_dialog_analysis_about
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_dialog_analysis_about)
add_test(NAME test_dialog_analysis_about COMMAND test_dialog_analysis_about)
set_tests_properties(test_dialog_analysis_about PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_typing_scenarios test_typing_scenarios.cpp)
target_link_libraries(test_typing_scenarios
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_typing_scenarios
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_typing_scenarios)
add_test(NAME test_typing_scenarios COMMAND test_typing_scenarios)
set_tests_properties(test_typing_scenarios PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 180
)

qt_add_executable(test_help_about test_help_about.cpp)
target_link_libraries(test_help_about
    PRIVATE
        nanovna_ui
        Qt6::Test
        Qt6::Widgets
)
target_include_directories(test_help_about
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/src
)
nanovna_set_warnings(test_help_about)
add_test(NAME test_help_about COMMAND test_help_about)
set_tests_properties(test_help_about PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

if(NANOVNA_ENABLE_SANITIZERS)
    # Must stay at the end of this file so every test registered above
    # receives the sanitizer environment. Source of truth for sanitizer
    # runtime options. Per-test ENVIRONMENT overrides inherited
    # ASAN_OPTIONS / UBSAN_OPTIONS / LSAN_OPTIONS, so CTest, CI, and the
    # sanitize preset all pick these up. Leak detection stays on; LSAN
    # exitcode=23 prevents an inherited exitcode=0 from hiding leaks.
    # Halt on the first report so CTest fails.
    set(nanovna_asan_options
        "detect_leaks=1:halt_on_error=1:abort_on_error=1:detect_stack_use_after_return=1:check_initialization_order=1")
    set(nanovna_ubsan_options "halt_on_error=1:print_stacktrace=1")
    set(nanovna_lsan_options "exitcode=23")
    get_property(nanovna_test_names DIRECTORY PROPERTY TESTS)
    foreach(nanovna_test_name IN LISTS nanovna_test_names)
        set_property(TEST ${nanovna_test_name} APPEND PROPERTY ENVIRONMENT
            "ASAN_OPTIONS=${nanovna_asan_options}"
            "UBSAN_OPTIONS=${nanovna_ubsan_options}"
            "LSAN_OPTIONS=${nanovna_lsan_options}"
        )
    endforeach()
endif()
