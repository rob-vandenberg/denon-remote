# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

# --- Version ------------------------------------------------------------
# program_files.cmake 2.0.52

# --- Version history ----------------------------------------------------
# v2.0.52: Initial release

# The files the program reads while it runs, beside the program: the icons, the receiver photos (not in git, so a clone
# from GitHub has none), the fonts and the licence. They are copied into the build folder and installed in the packages.
file(GLOB denon_remote_art CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/art/*.svg")
file(GLOB denon_remote_icons_dark CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/art/icons-dark/*.svg")
file(GLOB denon_remote_icons_light CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/art/icons-light/*.svg")
file(GLOB denon_remote_models CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/art/models/*.png"
     "${PROJECT_SOURCE_DIR}/art/models/*.svg")
file(GLOB denon_remote_fonts CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/fonts/*")

add_custom_target(denon-remote-files ALL)
function(denon_remote_beside_program folder)
    if(ARGN)
        add_custom_command(TARGET denon-remote-files POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/${folder}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ARGN} "${CMAKE_BINARY_DIR}/${folder}")
        install(FILES ${ARGN} DESTINATION "${folder}")
    endif()
endfunction()
denon_remote_beside_program(art ${denon_remote_art})
denon_remote_beside_program(art/icons-dark ${denon_remote_icons_dark})
denon_remote_beside_program(art/icons-light ${denon_remote_icons_light})
denon_remote_beside_program(art/models ${denon_remote_models})
denon_remote_beside_program(fonts ${denon_remote_fonts})
denon_remote_beside_program(. "${PROJECT_SOURCE_DIR}/LICENSE")
