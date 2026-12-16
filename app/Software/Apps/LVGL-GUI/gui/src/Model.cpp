/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   GUI-side state - see Model.hpp. The link to the service process.
 ******************************************************************************
 */

#include <cstring>

#include "gui/MainScreen.hpp"
#include "gui/Model.hpp"

#include "SDK/GUI/Button.hpp"
#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

namespace
{
/// How long a press has to be held to mean "end early" rather than "pause".
/// Long enough that a deliberate pause is never mistaken for an end, short
/// enough to feel like one gesture. Button.hpp: the screen owns this timing.
constexpr uint32_t kLongPressMs = 600u;
}  // namespace

Model::Model()
    : mScreen(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
    , mState()
    , mHaveState(false)
    , mPressed(false)
    , mReleaseHandled(false)
    , mPressMs(0)
{
    // The port owns the kernel's lifecycle slot and forwards each event here, and
    // it is also what delivers the service's messages on the GUI thread.
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
}

void Model::exitApp()
{
    LOG_INFO("Manually exiting the application\n");
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(nullptr);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);

    // No return on the watch: the kernel stops the GUI process. In the
    // simulator this makes the port's frame loop return.
    mKernel.sys.exit();
}

// --- Commands to the service ---

void Model::requestState()
{
    SDK::send_msg<brush::Message::RequestState>(mKernel);
}

void Model::tap()
{
    SDK::send_msg<brush::Message::Tap>(mKernel);
}

void Model::longPress()
{
    SDK::send_msg<brush::Message::LongPress>(mKernel);
}

// --- Buttons ---

void Model::keyEvent(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;

    switch (code)
    {
        case Btn::L1_PRESS:
            mPressed        = true;
            mPressMs        = mKernel.sys.getTimeMs();
            mReleaseHandled = false;
            break;

        case Btn::L1_RELEASE:
            if (mPressed)
            {
                mPressed        = false;
                // The click code queued behind this release must not fire the
                // same press a second time.
                mReleaseHandled = true;
                const uint32_t held = mKernel.sys.getTimeMs() - mPressMs;
                if (held >= kLongPressMs)
                {
                    longPress();
                }
                else
                {
                    tap();
                }
            }
            break;

        case Btn::L1:
            // A click with no press/release pair in front of it (a synthesised
            // click) still counts as a tap. The one that follows a release we
            // already handled is swallowed here.
            if (mReleaseHandled)
            {
                mReleaseHandled = false;
            }
            else
            {
                tap();
            }
            break;

        case Btn::R2:
            exitApp();
            break;

        default:
            break;
    }
}

// --- Lifecycle ---

void Model::onStart()
{
    LOG_INFO("started\n");
    requestState();
}

void Model::onFrame()
{
}

void Model::onResume()
{
    LOG_INFO("resumed\n");
    // Whatever happened while suspended, the display is stale.
    requestState();
}

void Model::onSuspend()
{
    LOG_INFO("suspended\n");
}

void Model::onStop()
{
    LOG_INFO("stopped\n");
}

// --- Service -> GUI ---

bool Model::customMessageHandler(SDK::MessageBase* message)
{
    if (message->getType() == brush::Message::STATE)
    {
        auto* msg = static_cast<brush::Message::State*>(message);

        // Field by field: MessageBase carries atomics and a non-copyable base,
        // so the struct cannot be assigned wholesale.
        mState.timerState    = msg->timerState;
        mState.quadrant      = msg->quadrant;
        mState.quadrantsDone = msg->quadrantsDone;
        mState.flags         = msg->flags;
        mState.elapsedMs     = msg->elapsedMs;
        mState.remainingMs   = msg->remainingMs;

        mHaveState = true;
        if (mScreen != nullptr)
        {
            mScreen->redraw();
        }
    }

    // Always true: these are one-way notifications and the sender does not read
    // the result, so reporting a failure would only add noise to its logs.
    return true;
}
