# NanoVNA-Saver Qt 6 / C++ port
# Copyright (C) 2019, 2020 Rune B. Broberg
# Copyright (C) 2020ff NanoVNA-Saver Authors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.21)

project(nanovna-saver-cpp
    VERSION 0.1.0
    DESCRIPTION "Qt 6 / C++20 port of NanoVNA-Saver"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets SerialPort CanvasPainter Test Gui)

qt_standard_project_setup()

option(NANOVNA_ENABLE_IGOR_H5XP "Enable Igor Pro HDF5 .h5xp export" ON)
option(NANOVNA_ENABLE_SANITIZERS
    "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
set(NANOVNA_IGOR_H5XP_ACTIVE OFF)
if(NANOVNA_ENABLE_IGOR_H5XP)
    find_package(HDF5 COMPONENTS C)
    if(HDF5_FOUND)
        set(NANOVNA_IGOR_H5XP_ACTIVE ON)
        message(STATUS "Igor Pro .h5xp export enabled (HDF5 C library)")
    else()
        message(FATAL_ERROR "NANOVNA_ENABLE_IGOR_H5XP=ON but the HDF5 C library was not found")
    endif()
endif()

if(NANOVNA_ENABLE_SANITIZERS)
    if(MSVC)
        message(FATAL_ERROR "NANOVNA_ENABLE_SANITIZERS requires GCC or Clang")
    endif()
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        message(WARNING
            "NANOVNA_ENABLE_SANITIZERS is most useful with CMAKE_BUILD_TYPE=Debug or RelWithDebInfo")
    endif()
    message(STATUS "ASan + UBSan enabled (-fno-sanitize-recover=all)")
endif()

function(nanovna_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /WX /utf-8)
        target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror
            -ffp-contract=off
        )
    endif()
    if(NANOVNA_ENABLE_SANITIZERS AND NOT MSVC)
        # Apply to every library, the app, and each QtTest binary. Static
        # libraries still need the compile flags so their objects are
        # instrumented; executables also need the matching link flags.
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=all
            -fno-omit-frame-pointer
        )
        target_link_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=all
        )
    endif()
endfunction()

add_library(nanovna_core STATIC
    src/core/version.cpp
    src/core/version.hpp
    src/core/RFTools.cpp
    src/core/RFTools.hpp
    src/core/SITools.cpp
    src/core/SITools.hpp
    src/core/Formatting.cpp
    src/core/Formatting.hpp
    src/core/Touchstone.cpp
    src/core/Touchstone.hpp
    src/core/Calibration.cpp
    src/core/Calibration.hpp
    src/core/TDR.cpp
    src/core/TDR.hpp
    src/core/Analysis.cpp
    src/core/Analysis.hpp
    src/core/Export.cpp
    src/core/Export.hpp
)
add_library(nanovna::core ALIAS nanovna_core)
target_include_directories(nanovna_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_include_directories(nanovna_core SYSTEM PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pocketfft
)
target_link_libraries(nanovna_core
    PUBLIC
        Qt6::Core
)
if(NANOVNA_IGOR_H5XP_ACTIVE)
    if(TARGET HDF5::HDF5)
        target_link_libraries(nanovna_core PUBLIC HDF5::HDF5)
    else()
        target_include_directories(nanovna_core SYSTEM PUBLIC ${HDF5_INCLUDE_DIRS})
        target_link_libraries(nanovna_core PUBLIC ${HDF5_C_LIBRARIES})
    endif()
    target_compile_definitions(nanovna_core PUBLIC NANOVNA_ENABLE_IGOR_H5XP=1)
    if(HDF5_IS_SHARED)
        target_compile_definitions(nanovna_core PRIVATE H5_BUILT_AS_DYNAMIC_LIB)
    endif()
endif()
target_compile_features(nanovna_core PUBLIC cxx_std_20)
nanovna_set_warnings(nanovna_core)

add_library(nanovna_hardware STATIC
    src/hardware/ProtocolParse.cpp
    src/hardware/ProtocolParse.h
    src/hardware/Transport.h
    src/hardware/MockTransport.cpp
    src/hardware/MockTransport.h
    src/hardware/SerialTransport.cpp
    src/hardware/SerialTransport.h
    src/hardware/DeviceDiscovery.cpp
    src/hardware/DeviceDiscovery.h
    src/hardware/VNA.cpp
    src/hardware/VNA.h
    src/hardware/NanoVNA.cpp
    src/hardware/NanoVNA.h
    src/hardware/NanoVNA_V2.cpp
    src/hardware/NanoVNA_V2.h
    src/hardware/LiteVNA64.cpp
    src/hardware/LiteVNA64.h
    src/hardware/VnaFactory.cpp
    src/hardware/VnaFactory.h
    src/hardware/ReplayVNA.cpp
    src/hardware/ReplayVNA.h
    src/hardware/SweepSettings.cpp
    src/hardware/SweepSettings.h
    src/hardware/SweepWorker.cpp
    src/hardware/SweepWorker.h
)
add_library(nanovna::hardware ALIAS nanovna_hardware)
target_include_directories(nanovna_hardware
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(nanovna_hardware
    PUBLIC
        nanovna_core
        Qt6::Core
        Qt6::SerialPort
)
target_compile_features(nanovna_hardware PUBLIC cxx_std_20)
nanovna_set_warnings(nanovna_hardware)

add_library(nanovna_chart_math STATIC
    src/ui/charts/ChartTypes.cpp
    src/ui/charts/ChartTypes.hpp
    src/ui/charts/ChartTheme.cpp
    src/ui/charts/ChartTheme.hpp
    src/ui/charts/TraceStyle.cpp
    src/ui/charts/TraceStyle.hpp
    src/ui/charts/TraceDash.cpp
    src/ui/charts/TraceDash.hpp
    src/ui/charts/ChartViewport.cpp
    src/ui/charts/ChartViewport.hpp
    src/ui/charts/AxisTicks.cpp
    src/ui/charts/AxisTicks.hpp
    src/ui/charts/AxisStyle.cpp
    src/ui/charts/AxisStyle.hpp
    src/ui/charts/AxisInteraction.cpp
    src/ui/charts/AxisInteraction.hpp
    src/ui/charts/MarkerModel.cpp
    src/ui/charts/MarkerModel.hpp
    src/ui/charts/MarkerStyle.cpp
    src/ui/charts/MarkerStyle.hpp
    src/ui/charts/MarkerHit.cpp
    src/ui/charts/MarkerHit.hpp
    src/ui/charts/HoverReadout.cpp
    src/ui/charts/HoverReadout.hpp
    src/ui/charts/HoverMode.cpp
    src/ui/charts/HoverMode.hpp
    src/ui/charts/MarkerStep.cpp
    src/ui/charts/MarkerStep.hpp
    src/ui/charts/SmithGridMath.cpp
    src/ui/charts/SmithGridMath.hpp
    src/ui/charts/ChartData.cpp
    src/ui/charts/ChartData.hpp
    src/ui/charts/OverlaySignal.cpp
    src/ui/charts/OverlaySignal.hpp
    src/ui/charts/TraceHit.cpp
    src/ui/charts/TraceHit.hpp
)
add_library(nanovna::chart_math ALIAS nanovna_chart_math)
target_include_directories(nanovna_chart_math
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(nanovna_chart_math
    PUBLIC
        nanovna_core
        Qt6::Core
        Qt6::Gui
)
target_compile_features(nanovna_chart_math PUBLIC cxx_std_20)
nanovna_set_warnings(nanovna_chart_math)

add_library(nanovna_session STATIC
    src/session/SweepRange.cpp
    src/session/SweepRange.hpp
    src/session/MarkerSearch.cpp
    src/session/MarkerSearch.hpp
    src/session/DisplayLayout.cpp
    src/session/DisplayLayout.hpp
    src/session/AnalysisReport.cpp
    src/session/AnalysisReport.hpp
    src/session/SessionSettings.cpp
    src/session/SessionSettings.hpp
    src/session/VnaController.cpp
    src/session/VnaController.hpp
    src/session/HardwareWorker.cpp
    src/session/HardwareWorker.hpp
)
add_library(nanovna::session ALIAS nanovna_session)
target_include_directories(nanovna_session
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(nanovna_session
    PUBLIC
        nanovna_core
        nanovna_hardware
        nanovna_chart_math
        Qt6::Core
)
target_compile_features(nanovna_session PUBLIC cxx_std_20)
nanovna_set_warnings(nanovna_session)

add_library(nanovna_ui STATIC
    src/ui/FileExtension.cpp
    src/ui/FileExtension.hpp
    src/ui/main_window.cpp
    src/ui/main_window.hpp
    src/ui/panels/SerialControlWidget.cpp
    src/ui/panels/SerialControlWidget.hpp
    src/ui/panels/SweepControlWidget.cpp
    src/ui/panels/SweepControlWidget.hpp
    src/ui/panels/MarkerControlWidget.cpp
    src/ui/panels/MarkerControlWidget.hpp
    src/ui/dialogs/CalibrationDialog.cpp
    src/ui/dialogs/CalibrationDialog.hpp
    src/ui/dialogs/AnalysisDialog.cpp
    src/ui/dialogs/AnalysisDialog.hpp
    src/ui/dialogs/DisplaySettingsDialog.cpp
    src/ui/dialogs/DisplaySettingsDialog.hpp
    src/ui/dialogs/AboutDialog.cpp
    src/ui/dialogs/AboutDialog.hpp
    src/ui/dialogs/ColorPaletteGrid.cpp
    src/ui/dialogs/ColorPaletteGrid.hpp
    src/ui/dialogs/GnomeColorPicker.cpp
    src/ui/dialogs/GnomeColorPicker.hpp
    src/ui/dialogs/TraceStyleDialog.cpp
    src/ui/dialogs/TraceStyleDialog.hpp
    src/ui/dialogs/MarkerStyleDialog.cpp
    src/ui/dialogs/MarkerStyleDialog.hpp
    src/ui/dialogs/AxisSettingsDialog.cpp
    src/ui/dialogs/AxisSettingsDialog.hpp
    src/ui/charts/ChartPopoutWindow.cpp
    src/ui/charts/ChartPopoutWindow.hpp
    src/ui/charts/ChartWidget.cpp
    src/ui/charts/ChartWidget.hpp
    src/ui/charts/FrequencyChart.cpp
    src/ui/charts/FrequencyChart.hpp
    src/ui/charts/LogMagChart.cpp
    src/ui/charts/LogMagChart.hpp
    src/ui/charts/SWRChart.cpp
    src/ui/charts/SWRChart.hpp
    src/ui/charts/PhaseChart.cpp
    src/ui/charts/PhaseChart.hpp
    src/ui/charts/GroupDelayChart.cpp
    src/ui/charts/GroupDelayChart.hpp
    src/ui/charts/TDRChart.cpp
    src/ui/charts/TDRChart.hpp
    src/ui/charts/SmithChart.cpp
    src/ui/charts/SmithChart.hpp
    src/ui/charts/RealImagChart.cpp
    src/ui/charts/RealImagChart.hpp
)
add_library(nanovna::ui ALIAS nanovna_ui)
target_include_directories(nanovna_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(nanovna_ui
    PUBLIC
        nanovna_core
        nanovna_hardware
        nanovna_chart_math
        nanovna_session
        Qt6::Widgets
        Qt6::CanvasPainter
        Qt6::SerialPort
)
target_compile_features(nanovna_ui PUBLIC cxx_std_20)
nanovna_set_warnings(nanovna_ui)

qt_add_executable(nanovna-saver-cpp
    src/main.cpp
)
target_link_libraries(nanovna-saver-cpp
    PRIVATE
        nanovna_ui
)
set_target_properties(nanovna-saver-cpp PROPERTIES
    WIN32_EXECUTABLE TRUE
)
nanovna_set_warnings(nanovna-saver-cpp)

enable_testing()
add_subdirectory(tests)

if(NANOVNA_ENABLE_SANITIZERS)
    # Leak detection stays on. Halt on the first ASan/UBSan report so CTest
    # fails instead of continuing after a recoverable diagnostic.
    set(nanovna_asan_options
        "detect_leaks=1:halt_on_error=1:abort_on_error=1:detect_stack_use_after_return=1:check_initialization_order=1")
    set(nanovna_ubsan_options "halt_on_error=1:print_stacktrace=1")
    get_property(nanovna_test_names DIRECTORY tests PROPERTY TESTS)
    foreach(nanovna_test_name IN LISTS nanovna_test_names)
        set_property(TEST ${nanovna_test_name} DIRECTORY tests APPEND PROPERTY ENVIRONMENT
            "ASAN_OPTIONS=${nanovna_asan_options}"
            "UBSAN_OPTIONS=${nanovna_ubsan_options}"
        )
    endforeach()
endif()
