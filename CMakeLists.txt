# SPDX-License-Identifier: AGPL-3.0-only
# Denon Remote, a system tray remote control for Denon AV receivers.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

cmake_minimum_required(VERSION 3.21)
project(denon-remote VERSION 2.0.57 LANGUAGES CXX)

# --- Version ------------------------------------------------------------
# CMakeLists.txt 2.0.52

# --- Version history ----------------------------------------------------
# v2.0.52: Initial release in C++, converted from the Python version 1.0.51

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
# The program and the tests stand side by side in the build folder, next to art/, fonts/ and LICENSE.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Svg Widgets)
if(NOT WIN32)
    find_package(Qt6 6.8 REQUIRED COMPONENTS DBus)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)  # Qt on X11 uses the same library
endif()
qt_standard_project_setup(REQUIRES 6.8)

include(cmake/warnings.cmake)
include(cmake/program_files.cmake)
add_subdirectory(src)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
