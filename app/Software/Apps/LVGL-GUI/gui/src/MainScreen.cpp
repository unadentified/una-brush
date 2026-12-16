/**
 ******************************************************************************
 * @file    MainScreen.cpp
 * @brief   The stub screen - one centred label, see MainScreen.hpp.
 ******************************************************************************
 */

#include "gui/MainScreen.hpp"

#include <cstdio>

#include "SDK/GUI/Color.hpp"
#include "SDK/GUI/LVGL/Draw.hpp"

#include "gui/Model.hpp"

namespace Draw = SDK::LVGL::Draw;

namespace
{
/// The label's box: 200 px wide across the Ø216 glass, centred on it. The font
/// is the SDK's own fallback face (Montserrat 14, enabled in the SDK's lv_conf.h
/// and returned by the port's weak una_lvgl_default_font()), so this screen
/// needs no generated font asset.
constexpr int32_t kLabelX = 20;
constexpr int32_t kLabelY = 108;
constexpr int32_t kLabelW = 200;
}  // namespace

MainScreen::MainScreen(Model& model)
    : mModel(model)
    , mRoot(nullptr)
    , mLabel(nullptr)
    , mBuf{0}
{
    mRoot = lv_obj_create(nullptr);
    Draw::applyScreen(mRoot);   // black to start with
    lv_obj_add_event_cb(mRoot, &MainScreen::keyEventCb, LV_EVENT_KEY, this);

    mLabel = Draw::label(mRoot, &lv_font_montserrat_14, "Brush", kLabelX, kLabelY, kLabelW,
                         LV_TEXT_ALIGN_CENTER, SDK::GUI::Color::WHITE);

    mModel.bind(this);
    redraw();
}

MainScreen::~MainScreen()
{
    mModel.bind(nullptr);
    lv_obj_delete(mRoot);
}

void MainScreen::keyEventCb(lv_event_t* e)
{
    auto* self = static_cast<MainScreen*>(lv_event_get_user_data(e));
    self->onKey(static_cast<uint8_t>(lv_event_get_key(e)));
}

void MainScreen::onKey(uint8_t code)
{
    // The model owns the press/release timing and the two actions; the screen
    // only forwards what the kernel delivered.
    mModel.keyEvent(code);
}

void MainScreen::redraw()
{
    const brush::Message::State& s = mModel.state();

    if (!mModel.haveState() || s.timerState == 0u /* Idle */)
    {
        std::snprintf(mBuf, sizeof mBuf, "Brush");
    }
    else
    {
        // Elapsed seconds as M:SS. The stub shows the count the service is
        // keeping; the faces card replaces this with the ring and the summary.
        const uint32_t total = s.elapsedMs / 1000u;
        std::snprintf(mBuf, sizeof mBuf, "Brush %u:%02u",
                      static_cast<unsigned>(total / 60u),
                      static_cast<unsigned>(total % 60u));
    }

    lv_label_set_text(mLabel, mBuf);
}
