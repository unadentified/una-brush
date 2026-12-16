/**
 ******************************************************************************
 * @file    MainScreen.hpp
 * @brief   The one screen this card draws: a single centred label.
 *
 * No ring, no faces, no streaks - those are the faces card. This screen exists
 * so the GUI process links and the service has something to push to.
 ******************************************************************************
 */

#ifndef GUI_MAINSCREEN_HPP
#define GUI_MAINSCREEN_HPP

#include <cstdint>

#include "lvgl.h"

class Model;

class MainScreen
{
public:
    explicit MainScreen(Model& model);
    ~MainScreen();

    lv_obj_t* root() const { return mRoot; }

    /// Re-read the model's snapshot into the label.
    void redraw();

private:
    static void keyEventCb(lv_event_t* e);
    void onKey(uint8_t code);

    Model&    mModel;
    lv_obj_t* mRoot;
    lv_obj_t* mLabel;
    char      mBuf[24];
};

#endif  // GUI_MAINSCREEN_HPP
