# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

# --- Version ------------------------------------------------------------
# warnings.cmake 2.0.52

# --- Version history ----------------------------------------------------
# v2.0.52: Initial release

# Warnings are errors in every target of our own, so a clean build is checked by the build itself.
function(denon_remote_strict_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endfunction()
