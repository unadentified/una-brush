# Sources and include directories of the Brush GUI process, the LVGL
# counterpart of TouchGFX-GUI/touchgfx.cmake.
#
# The app ships its own font faces rather than borrowing the SDK's Montserrat 14
# fallback: only that one size is compiled into LVGL and it is far too small for
# a countdown. assets/fonts/*.c are generated - and committed - by the SDK's
# generator, so the build needs no Node.js:
#
#   python3 $UNA_SDK/Utilities/Scripts/lvgl_assets/lvgl_assets.py \
#       app/Software/Apps/LVGL-GUI/assets/assets.json
#
# The *.c glob below is not optional: without it the generated faces are never
# compiled and the GUI links with "undefined reference to brush_time_72" -
# the trap the SDK's own asset guidance calls out.
file(GLOB_RECURSE GUI_APP_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/gui/src/*.cpp
    ${CMAKE_CURRENT_LIST_DIR}/assets/fonts/*.c
)

set(GUI_APP_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/gui/include
)
