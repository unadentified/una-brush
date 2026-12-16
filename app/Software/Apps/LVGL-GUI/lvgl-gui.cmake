# Sources and include directories of the Brush GUI process, the LVGL
# counterpart of TouchGFX-GUI/touchgfx.cmake. This card draws one label and
# ships no generated font or image assets: the stub asks for the SDK's own
# Montserrat 14, which Libs/Header/SDK/Port/LVGL/lv_conf.h keeps enabled as the
# fallback behind una_lvgl_default_font().
file(GLOB_RECURSE GUI_APP_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/gui/src/*.cpp
)

set(GUI_APP_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/gui/include
)
