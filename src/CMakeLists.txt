# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

# --- Version ------------------------------------------------------------
# src/CMakeLists.txt 2.0.52

# --- Version history ----------------------------------------------------
# v2.0.52: Initial release

# Everything but main() is a library, so the tests use the same code as the program.
qt_add_library(denon_remote_parts STATIC
    core/app_info.cpp core/app_info.h
    core/arp_question.cpp core/arp_question.h
    core/autostart.cpp core/autostart.h
    core/command_line.cpp core/command_line.h
    core/config.cpp core/config.h
    core/device_info.cpp core/device_info.h
    core/discovery.cpp core/discovery.h
    core/install_kind.cpp core/install_kind.h
    core/model_picture.cpp core/model_picture.h
    core/protocol.cpp core/protocol.h
    core/receiver.cpp core/receiver.h
    core/releases.cpp core/releases.h
    core/running_copy.cpp core/running_copy.h
    core/state.cpp core/state.h
    core/state_commands.cpp core/state_messages.cpp
    core/updater.cpp core/updater.h
    core/updater_download.cpp core/updater_install.cpp
    ui/about_box.cpp ui/about_box.h
    ui/application.cpp ui/application.h
    ui/application_dialogs.cpp
    ui/dialog_look.cpp ui/dialog_look.h
    ui/flyouts.cpp ui/flyouts.h
    ui/free_place.cpp ui/free_place.h
    ui/icons.cpp ui/icons.h
    ui/kwin_rule.cpp ui/kwin_rule.h
    ui/position_saver.cpp ui/position_saver.h
    ui/qt_setup.cpp ui/qt_setup.h
    ui/remote_window.cpp ui/remote_window.h
    ui/remote_window_build.cpp ui/remote_window_flyouts.cpp ui/remote_window_refresh.cpp ui/remote_window_size.cpp
    ui/taskbar_theme.cpp ui/taskbar_theme.h
    ui/theme.cpp ui/theme.h
    ui/tray.cpp ui/tray.h
    ui/update_window.cpp ui/update_window.h
    ui/volume_slider.cpp ui/volume_slider.h
)
target_include_directories(denon_remote_parts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(denon_remote_parts PRIVATE DENON_REMOTE_VERSION="${PROJECT_VERSION}")
target_link_libraries(denon_remote_parts PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Svg Qt6::Widgets)
if(NOT WIN32)
    target_link_libraries(denon_remote_parts PUBLIC Qt6::DBus PkgConfig::XCB)
endif()
denon_remote_strict_warnings(denon_remote_parts)

qt_add_executable(denon-remote app/main.cpp)
set_target_properties(denon-remote PROPERTIES WIN32_EXECUTABLE ON)  # a window program, never a console one
target_link_libraries(denon-remote PRIVATE denon_remote_parts)
add_dependencies(denon-remote denon-remote-files)
denon_remote_strict_warnings(denon-remote)
install(TARGETS denon-remote RUNTIME DESTINATION .)

if(WIN32)
    # The application icon is art/denon-remote.svg (G-51): the Windows icon is made from it at every build, for the
    # program file (packaging/denon-remote.rc) and the setup, and never kept in git.
    qt_add_executable(denon-remote-icon-maker tools/icon_maker.cpp)
    set_target_properties(denon-remote-icon-maker PROPERTIES WIN32_EXECUTABLE OFF)
    target_link_libraries(denon-remote-icon-maker PRIVATE Qt6::Gui Qt6::Svg)
    set(denon_remote_ico "${PROJECT_SOURCE_DIR}/packaging/icons/denon-remote.ico")
    string(REPLACE ";" "$<SEMICOLON>" denon_remote_path "$ENV{PATH}")
    add_custom_command(OUTPUT "${denon_remote_ico}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_SOURCE_DIR}/packaging/icons"
        COMMAND ${CMAKE_COMMAND} -E env "PATH=$<TARGET_FILE_DIR:Qt6::Core>$<SEMICOLON>${denon_remote_path}"
                $<TARGET_FILE:denon-remote-icon-maker> "${PROJECT_SOURCE_DIR}/art/denon-remote.svg" "${denon_remote_ico}"
        DEPENDS denon-remote-icon-maker "${PROJECT_SOURCE_DIR}/art/denon-remote.svg"
        VERBATIM)
    add_custom_target(denon-remote-windows-icon DEPENDS "${denon_remote_ico}")
    add_dependencies(denon-remote denon-remote-windows-icon)
    # The program file's own version and names, seen in its Properties on Windows.
    set(DENON_REMOTE_VERSION_COMMAS "${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0")
    configure_file("${PROJECT_SOURCE_DIR}/packaging/denon-remote.rc.in" "${CMAKE_BINARY_DIR}/denon-remote.rc" @ONLY)
    target_sources(denon-remote PRIVATE "${CMAKE_BINARY_DIR}/denon-remote.rc")
endif()
