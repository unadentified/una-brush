/**
 ******************************************************************************
 * @file    GuiApp.cpp
 * @brief   The GUI entry: builds the model and shows the one screen.
 *
 * una_lvgl_app_init() is the hook the SDK's LVGL entry point calls once LVGL
 * and the display are up. It owns the model and the screen for the life of the
 * process, both constructed into static storage so the app allocates nothing on
 * the heap.
 ******************************************************************************
 */

#include <new>

#include "gui/MainScreen.hpp"
#include "gui/Model.hpp"

#include "SDK/GUI/LVGL/Draw.hpp"

namespace
{
alignas(Model)      uint8_t sModelStorage[sizeof(Model)];
alignas(MainScreen) uint8_t sScreenStorage[sizeof(MainScreen)];
}  // namespace

extern "C" void una_lvgl_app_init(void)
{
    SDK::LVGL::Draw::init();
    Model*      model  = new (sModelStorage) Model();
    MainScreen* screen = new (sScreenStorage) MainScreen(*model);
    lv_screen_load(screen->root());
}
