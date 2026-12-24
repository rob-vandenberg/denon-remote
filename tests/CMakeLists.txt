# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

# --- Version ------------------------------------------------------------
# tests/CMakeLists.txt 2.0.52

# --- Version history ----------------------------------------------------
# v2.0.52: Initial release

qt_add_library(denon_remote_testing STATIC fake_receiver.cpp fake_receiver.h program_test.cpp program_test.h)
target_include_directories(denon_remote_testing PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(denon_remote_testing PUBLIC denon_remote_parts Qt6::Test)
denon_remote_strict_warnings(denon_remote_testing)

foreach(name IN ITEMS test_core test_dialogs test_remote test_sound_modes test_updates test_window_look)
    qt_add_executable(${name} ${name}.cpp)
    set_target_properties(${name} PROPERTIES WIN32_EXECUTABLE OFF)
    target_link_libraries(${name} PRIVATE denon_remote_testing)
    add_dependencies(${name} denon-remote-files)
    denon_remote_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 20)
endforeach()
# These two run many tests that wait for the receiver's own pace, each of a few seconds.
set_tests_properties(test_remote test_sound_modes PROPERTIES TIMEOUT 60)
