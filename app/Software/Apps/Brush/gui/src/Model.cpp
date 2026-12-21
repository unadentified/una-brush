/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   GUI-side state - see Model.hpp. The link to the service process.
 ******************************************************************************
 */

#include <cstring>

#include "gui/MainScreen.hpp"
#include "gui/Model.hpp"

#include "BrushTimer.hpp"   // TimerState, for the BACK key's guard

#include "SDK/GUI/Button.hpp"
#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

Model::Model()
    : mScreen(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
    , mState()
    , mHaveState(false)
    , mFace(Face::Timer)
    , mTutorialPage(kNoTutorial)
    , mExportPending(false)
    , mExitHoldMs(-1)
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

void Model::finishTutorial()
{
    mTutorialPage = kNoTutorial;
    SDK::send_msg<brush::Message::TutorialDone>(mKernel);
    if (mScreen != nullptr)
    {
        mScreen->redraw();
    }
}

void Model::longPress()
{
    SDK::send_msg<brush::Message::LongPress>(mKernel);
}

void Model::requestExport()
{
    mExportPending = true;
    SDK::send_msg<brush::Message::ExportCsv>(mKernel);
}

// --- Faces ---

void Model::setFace(Face face)
{
    if (face == mFace)
    {
        return;
    }
    mFace = face;

    // Entering Menu asks for nothing: the export is an ACTION, taken by SELECT.
    // A face that writes a file every time it is glanced at is a face the wearer
    // cannot open to read.
    if (mScreen != nullptr)
    {
        mScreen->redraw();
    }
}

void Model::nextFace()
{
    const uint8_t n = static_cast<uint8_t>(Face::Count);
    setFace(static_cast<Face>((static_cast<uint8_t>(mFace) + 1u) % n));
}

void Model::prevFace()
{
    const uint8_t n = static_cast<uint8_t>(Face::Count);
    setFace(static_cast<Face>((static_cast<uint8_t>(mFace) + n - 1u) % n));
}

// --- Buttons ---

bool Model::decodeKey(uint8_t code, Key& key, Edge& edge)
{
    namespace Btn = SDK::GUI::Button;

    struct Row
    {
        uint8_t code;
        Key     key;
        Edge    edge;
    };
    static const Row kRows[] = {
        {Btn::L1,         Key::L1, Edge::Click},
        {Btn::L1_PRESS,   Key::L1, Edge::Press},
        {Btn::L1_RELEASE, Key::L1, Edge::Release},
        {Btn::L2,         Key::L2, Edge::Click},
        {Btn::L2_PRESS,   Key::L2, Edge::Press},
        {Btn::L2_RELEASE, Key::L2, Edge::Release},
        {Btn::R1,         Key::R1, Edge::Click},
        {Btn::R1_PRESS,   Key::R1, Edge::Press},
        {Btn::R1_RELEASE, Key::R1, Edge::Release},
        {Btn::R2,         Key::R2, Edge::Click},
        {Btn::R2_PRESS,   Key::R2, Edge::Press},
        {Btn::R2_RELEASE, Key::R2, Edge::Release},
    };

    for (const Row& row : kRows)
    {
        if (row.code == code)
        {
            key  = row.key;
            edge = row.edge;
            return true;
        }
    }
    return false;
}

void Model::keyEvent(uint8_t code)
{
    Key  key;
    Edge edge;
    if (!decodeKey(code, key, edge))
    {
        return;   // L1R2 and anything else this screen does not bind
    }

    const uint32_t now = mKernel.sys.getTimeMs();
    KeyState&      st  = mKeys[static_cast<uint8_t>(key)];

    switch (edge)
    {
        case Edge::Press:
            st.down    = true;
            st.pressMs = now;
            // BACK shows the exit ring from the first frame it is down, at zero
            // progress, so the hold is visible before the first tick measures it.
            if (key == Key::R2)
            {
                mExitHoldMs = 0;
                if (mScreen != nullptr)
                {
                    mScreen->redraw();
                }
            }
            break;

        case Edge::Click:
            // press -> click -> release: while the press is still down, this
            // click is the tail of it and the release will act. Acting here as
            // well is what started and immediately paused a session.
            if (!st.down)
            {
                onShortPress(key);   // a synthesised click, with no press pair
            }
            break;

        case Edge::Release:
            if (st.down)
            {
                st.down     = false;
                const uint32_t held = now - st.pressMs;
                if (held >= kLongPressMs)
                {
                    // A completed exit hold leaves its ring full until
                    // exitApp() takes the display down; nothing is flashed.
                    onLongPress(key);
                }
                else
                {
                    // A short press clears the exit ring whether or not the
                    // press had any other effect; BACK with no session still
                    // has to take its own indicator away.
                    const bool showingHold = (key == Key::R2);
                    if (showingHold)
                    {
                        mExitHoldMs = -1;
                    }
                    onShortPress(key);
                    if (showingHold && mScreen != nullptr)
                    {
                        mScreen->redraw();
                    }
                }
            }
            break;

        default:
            break;
    }
}

void Model::onShortPress(Key key)
{
    switch (key)
    {
        case Key::R1:
            // The first-run pages own SELECT while they are up: nothing else in
            // the app may start from under them.
            if (tutorialVisible())
            {
                if (mTutorialPage + 1u < 2u)
                {
                    mTutorialPage = static_cast<uint8_t>(mTutorialPage + 1u);
                    if (mScreen != nullptr)
                    {
                        mScreen->redraw();
                    }
                }
                else
                {
                    finishTutorial();
                }
                break;
            }

            // SELECT acts only where the face shows an action. Timer marks it
            // with the amber arc: start, pause, resume, clear a finished
            // session. Menu prints its hint and runs the export. Today and
            // Week are read-only history and show no action, so SELECT does
            // nothing there - a press must never start a session the glass
            // does not advertise.
            if (mFace == Face::Menu)
            {
                requestExport();
                if (mScreen != nullptr)
                {
                    mScreen->redraw();
                }
            }
            else if (mFace == Face::Timer)
            {
                tap();
            }
            break;

        case Key::L1: if (!tutorialVisible()) { prevFace(); } break;
        case Key::L2: if (!tutorialVisible()) { nextFace(); } break;

        case Key::R2:
        {
            // BACK on the pages skips them: a wearer who knows the app should
            // not have to read it to get to the timer.
            if (tutorialVisible())
            {
                finishTutorial();
                break;
            }

            // BACK. It stops a session - including one still in the get-ready
            // count - and does nothing at all when there is none, so a stray
            // press cannot close the app. Leaving is the HOLD, below.
            const uint8_t st = mState.timerState;
            if (st == static_cast<uint8_t>(brush::TimerState::Prep) ||
                st == static_cast<uint8_t>(brush::TimerState::Running) ||
                st == static_cast<uint8_t>(brush::TimerState::Paused))
            {
                longPress();   // the "end early" message; the service folds it
            }
            break;
        }

        default: break;
    }
}

void Model::onLongPress(Key key)
{
    switch (key)
    {
        case Key::R2:
            // The hold is the way out of the app, always: BACK (a short press)
            // now stops a session, so the gesture that closes the app has to be
            // one a wet hand cannot make by accident.
            exitApp();
            break;

        // L1/L2 have no long-press action. The kernel reserves L2-hold for
        // music control (SDK guidance: do not bind it silently), and a long L1
        // must not end a session - R2 is the gesture that does.
        case Key::L1:
        case Key::L2:
        case Key::R1:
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
    // 10 Hz lifecycle tick: the only clock the GUI has for measuring a hold
    // that has not finished yet. The release edge is still the authority on
    // whether the hold exits; this just moves the ring in between.
    const KeyState& r2 = mKeys[static_cast<uint8_t>(Key::R2)];
    int32_t held = -1;
    if (r2.down)
    {
        const uint32_t elapsed = mKernel.sys.getTimeMs() - r2.pressMs;
        held = (elapsed >= kLongPressMs) ? static_cast<int32_t>(kLongPressMs)
                                         : static_cast<int32_t>(elapsed);
    }
    if (held == mExitHoldMs)
    {
        return;
    }
    mExitHoldMs = held;
    if (mScreen != nullptr)
    {
        mScreen->redraw();
    }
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
        mState.prepRemainingMs = msg->prepRemainingMs;

        mState.streak     = msg->streak;
        mState.todayTicks = msg->todayTicks;
        mState.weekMask   = msg->weekMask;
        mState.lastHour   = msg->lastHour;
        mState.lastMinute = msg->lastMinute;
        mState.lastDayAge = msg->lastDayAge;

        mState.exportState = msg->exportState;
        mState.exportFail  = msg->exportFail;
        mState.exportRows  = msg->exportRows;

        mState.weekdayToday = msg->weekdayToday;

        // The service owns the marker; the GUI only follows the flag. A page
        // that is already up stays on its page across a redraw.
        if ((mState.flags & brush::Message::FLAG_SHOW_TUTORIAL) != 0u)
        {
            if (mTutorialPage == kNoTutorial)
            {
                mTutorialPage = 0u;
            }
        }
        else
        {
            mTutorialPage = kNoTutorial;
        }

        mHaveState = true;

        // Any snapshot after the request closes the waiting state: the export
        // handler pushes its own snapshot when it is done.
        mExportPending = false;

        if (mScreen != nullptr)
        {
            mScreen->redraw();
        }
    }

    // Always true: these are one-way notifications and the sender does not read
    // the result, so reporting a failure would only add noise to its logs.
    return true;
}
